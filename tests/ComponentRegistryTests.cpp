// Component registry without a GPU, an ImGui context or a window: field offsets (including the
// padding MSVC calls C4324), world and prefab JSON, and the load rules.

#include "Test.h"

#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <spdlog/sinks/base_sink.h>

#include <Emerald/Core/Log.h>
#include <Emerald/Entity/ComponentRegistry.h>
#include <Emerald/Entity/Components.h>

using namespace Emerald;

namespace {

void Ready()
{
    Log::Init({}); // console only; duplicates, bad files and prefab ids are logged
}

struct Health {
    i32 Points = 10;
    f32 Regen = 0.5f;
};
struct Frozen {};
struct Link {
    Entity Target;
    i32 Marker = 0;
};
struct Glow {
    f32 Strength = 1.0f;
    f32 Age = 0.0f;
};
struct Label {
    std::string Text;
    i32 Count = 0;
};

void RegisterSamples(ComponentRegistry& registry)
{
    RegisterEngineComponents(registry);
    registry.Add<Health>("Health").Field("points", &Health::Points).Field("regen", &Health::Regen);
    registry.AddTag<Frozen>("Frozen");
    registry.Add<Link>("Link").Field("target", &Link::Target).Field("marker", &Link::Marker);
    registry.Add<Glow>("Glow")
        .Field("strength", &Glow::Strength)
        .Field("age", &Glow::Age)
        .Transient();
}

const FieldDesc* Field(const ComponentDesc& desc, std::string_view name)
{
    for (const FieldDesc& field : desc.Fields)
        if (field.Name == name)
            return &field;
    return nullptr;
}

const Link* FindLink(World& world, i32 marker)
{
    const Link* found = nullptr;
    world.Each<Link>([&](Entity, Link& link) {
        if (link.Marker == marker)
            found = &link;
    });
    return found;
}

// spdlog lines from one test. Removed from the logger when the test returns.
class LineSink final : public spdlog::sinks::base_sink<std::mutex> {
public:
    std::vector<std::string> Lines;

protected:
    void sink_it_(const spdlog::details::log_msg& message) override
    {
        spdlog::memory_buf_t formatted;
        formatter_->format(message, formatted);
        Lines.emplace_back(formatted.data(), formatted.size());
    }
    void flush_() override {}
};

struct LogCapture {
    std::shared_ptr<LineSink> Sink = std::make_shared<LineSink>();
    LogCapture()
    {
        Ready();
        Sink->set_pattern("%v");
        Log::Core()->sinks().push_back(Sink);
    }
    ~LogCapture()
    {
        auto& sinks = Log::Core()->sinks();
        for (auto it = sinks.begin(); it != sinks.end();) {
            if (*it == Sink)
                it = sinks.erase(it);
            else
                ++it;
        }
    }
    [[nodiscard]] bool Contains(std::string_view text) const
    {
        for (const std::string& line : Sink->Lines)
            if (line.find(text) != std::string::npos)
                return true;
        return false;
    }
};

} // namespace

TEST(ComponentRegistryOffsets)
{
    Ready();
    static_assert(std::is_standard_layout_v<Transform>);
    static_assert(std::is_standard_layout_v<Velocity>);
    static_assert(std::is_standard_layout_v<PreviousTransform>);
    static_assert(std::is_standard_layout_v<SpriteRenderer>);
    static_assert(std::is_standard_layout_v<SpriteOptions>);
    static_assert(std::is_standard_layout_v<Collider>);

    ComponentRegistry registry;
    RegisterEngineComponents(registry);
    const usize count = registry.GetComponents().size();
    RegisterEngineComponents(registry); // a second call adds nothing
    CHECK(registry.GetComponents().size() == count);
    CHECK(!registry.Find("Doomed")); // World::Doomed is never registered

    const ComponentDesc* transform = registry.Find("Transform");
    const ComponentDesc* velocity = registry.Find("Velocity");
    const ComponentDesc* previous = registry.Find("PreviousTransform");
    const ComponentDesc* sprite = registry.Find("SpriteRenderer");
    const ComponentDesc* collider = registry.Find("Collider");
    CHECK(transform && velocity && previous && sprite && collider);
    CHECK(previous->Transient);
    CHECK(registry.Find("Animator") && registry.Find("Animator")->Write);

    const FieldDesc* position = Field(*transform, "position");
    const FieldDesc* rotation = Field(*transform, "rotation");
    const FieldDesc* scale = Field(*transform, "scale");
    CHECK(position && position->Offset == offsetof(Transform, Position));
    CHECK(rotation && rotation->Angle && rotation->Offset == offsetof(Transform, Rotation));
    CHECK(scale && scale->Offset == offsetof(Transform, Scale));

    CHECK(Field(*velocity, "linear")->Offset == offsetof(Velocity, Linear));
    CHECK(Field(*velocity, "angular")->Offset == offsetof(Velocity, Angular));
    CHECK(!Field(*velocity, "angular")->Angle); // radians per second, not an angle

    const FieldDesc* previousPosition = Field(*previous, "position");
    const FieldDesc* valid = Field(*previous, "valid");
    CHECK(previousPosition && previousPosition->Offset == offsetof(PreviousTransform, Value) +
                                                              offsetof(Transform, Position));
    CHECK(valid && valid->Transient && valid->Offset == offsetof(PreviousTransform, Valid));

    const FieldDesc* tint = Field(*sprite, "tint");
    const FieldDesc* layer = Field(*sprite, "layer");
    const FieldDesc* image = Field(*sprite, "image");
    // SpriteOptions::Tint is alignas(16). The dummy-object offset includes that padding.
    CHECK(tint && tint->Color &&
          tint->Offset == offsetof(SpriteRenderer, Options) + offsetof(SpriteOptions, Tint));
    CHECK(tint->Offset != offsetof(SpriteOptions, Tint));
    CHECK(layer && layer->Offset == offsetof(SpriteRenderer, Layer));
    CHECK(image && image->Kind == FieldKind::Sprite &&
          image->Offset == offsetof(SpriteRenderer, Image));
    CHECK(Field(*sprite, "normalMap")->Kind == FieldKind::Texture);
    CHECK(Field(*sprite, "normalMap")->Offset ==
          offsetof(SpriteRenderer, Options) + offsetof(SpriteOptions, NormalMap));

    const FieldDesc* shape = Field(*collider, "shape");
    CHECK(shape && shape->Offset == offsetof(Collider, Shape));
    CHECK(shape->Values.size() == 2 && shape->Values[0] == "Circle" && shape->Values[1] == "Box");
    CHECK(Field(*collider, "halfSize")->Offset == offsetof(Collider, HalfSize));
    CHECK(Field(*collider, "mask")->Offset == offsetof(Collider, Mask));
}

TEST(ComponentRegistryRoundTrip)
{
    Ready();
    ComponentRegistry registry;
    RegisterSamples(registry);

    World world;
    Entity gone = world.Spawn();
    gone.Destroy();
    world.Flush(); // the next ids carry a version, so a raw id will not match a fresh world

    Entity anchor = world.Spawn();
    anchor.Add<Health>(Health{.Points = 11, .Regen = 0.25f});
    anchor.Add<Transform>(Transform{.Position = {1.0f, 2.0f}});

    Entity ship = world.Spawn();
    ship.Add<Transform>(
        Transform{.Position = {10.0f, 20.0f}, .Rotation = 0.5f, .Scale = {2.0f, 3.0f}});
    ship.Add<Velocity>(Velocity{.Linear = {4.0f, 5.0f}, .Angular = 0.25f});
    ship.Add<Collider>(Collider{.Shape = ColliderShape::Box,
                                .Radius = 8.0f,
                                .HalfSize = {6.0f, 7.0f},
                                .Offset = {1.0f, 2.0f},
                                .Layer = 3u,
                                .Mask = 0xA5A5A5A5u});
    ship.Add<Health>(Health{.Points = 9, .Regen = 1.5f});
    ship.Add<Frozen>();
    ship.Add<Link>(Link{.Target = anchor, .Marker = 7});
    ship.Add<Glow>(Glow{.Strength = 2.0f, .Age = 4.0f});
    ship.Add<PreviousTransform>(
        PreviousTransform{.Value = Transform{.Position = {8.0f, 9.0f}}, .Valid = true});

    const u32 savedAnchor = anchor.ToU32();
    const std::string json = WorldToJson(world, registry);
    CHECK(json.find("\"PreviousTransform\"") != std::string::npos);
    CHECK(json.find("\"age\"") != std::string::npos);
    CHECK(json.find("\"Frozen\"") != std::string::npos);

    const std::unique_ptr<World> loaded = ParseWorld(json, registry);
    CHECK(loaded && loaded->GetCount() == 2);

    const Link* link = FindLink(*loaded, 7);
    CHECK(link);
    CHECK(link->Target.IsValid());
    CHECK(link->Target.GetWorld() == loaded.get());
    CHECK(link->Target.Get<Health>().Points == 11);
    CHECK(link->Target.Get<Health>().Regen == 0.25f);
    // The saved id carried EnTT's version bits. The new handle is a different id in the new world.
    CHECK(link->Target.ToU32() != savedAnchor);

    bool sawShip = false;
    loaded->Each<Health>([&](Entity entity, Health& health) {
        if (health.Points != 9)
            return;
        sawShip = true;
        CHECK(health.Regen == 1.5f);
        CHECK(entity.Has<Frozen>());
        const Transform& transform = entity.Get<Transform>();
        CHECK_NEAR(transform.Position, Vec2(10.0f, 20.0f));
        CHECK_NEAR(transform.Rotation, 0.5f);
        CHECK_NEAR(transform.Scale, Vec2(2.0f, 3.0f));
        const Velocity& velocity = entity.Get<Velocity>();
        CHECK_NEAR(velocity.Linear, Vec2(4.0f, 5.0f));
        CHECK_NEAR(velocity.Angular, 0.25f);
        const Collider& collider = entity.Get<Collider>();
        CHECK(collider.Shape == ColliderShape::Box);
        CHECK_NEAR(collider.Radius, 8.0f);
        CHECK_NEAR(collider.HalfSize, Vec2(6.0f, 7.0f));
        CHECK_NEAR(collider.Offset, Vec2(1.0f, 2.0f));
        CHECK(collider.Layer == 3u && collider.Mask == 0xA5A5A5A5u);
        CHECK(entity.Get<Glow>().Age == 4.0f);
        CHECK_NEAR(entity.Get<Glow>().Strength, 2.0f);
        const PreviousTransform& previous = entity.Get<PreviousTransform>();
        CHECK(previous.Valid);
        CHECK_NEAR(previous.Value.Position, Vec2(8.0f, 9.0f));
    });
    CHECK(sawShip);

    // Saving the loaded world again parses to the same values.
    const std::unique_ptr<World> again = ParseWorld(WorldToJson(*loaded, registry), registry);
    CHECK(again && FindLink(*again, 7) && FindLink(*again, 7)->Target.Get<Health>().Points == 11);
}

TEST(ComponentRegistryUnknownAndDefaults)
{
    Ready();
    ComponentRegistry registry;
    RegisterSamples(registry);
    LogCapture log;

    const char* json = R"({
        "format": "emerald-world",
        "version": 1,
        "entities": [{
            "id": 4,
            "Health": { "points": 4, "nope": true },
            "Ghost": { "x": 1 },
            "Frozen": {}
        }]
    })";
    const std::unique_ptr<World> world = ParseWorld(json, registry);
    CHECK(world && world->GetCount() == 1);
    bool saw = false;
    world->Each<Health>([&](Entity entity, Health& health) {
        saw = true;
        CHECK(health.Points == 4);
        CHECK(health.Regen == 0.5f); // missing: the default
        CHECK(entity.Has<Frozen>());
    });
    CHECK(saw);
    CHECK(log.Contains("unknown component"));
    CHECK(log.Contains("Ghost"));
}

TEST(ComponentRegistryEntityRemap)
{
    Ready();
    ComponentRegistry registry;
    RegisterSamples(registry);

    const char* json = R"({
        "format": "emerald-world",
        "version": 1,
        "entities": [
            { "id": 4, "Health": { "points": 11 } },
            { "id": 5, "Link": { "target": 4, "marker": 2 } },
            { "id": 6, "Link": { "target": 123456, "marker": 3 } },
            { "Link": { "marker": 4 } }
        ]
    })";
    const std::unique_ptr<World> world = ParseWorld(json, registry);
    CHECK(world && world->GetCount() == 4);
    const Link* hit = FindLink(*world, 2);
    const Link* dangling = FindLink(*world, 3);
    const Link* missing = FindLink(*world, 4);
    CHECK(hit && hit->Target.IsValid() && hit->Target.Get<Health>().Points == 11);
    CHECK(dangling && !dangling->Target.IsValid());
    CHECK(missing && !missing->Target.IsValid());
}

TEST(ComponentRegistryPrefabEntityAndTransient)
{
    Ready();
    ComponentRegistry registry;
    RegisterSamples(registry);

    World world;
    Entity gone = world.Spawn();
    gone.Destroy();
    world.Flush(); // anchor's id is not 0, so the prefab warns when it clears the link
    Entity anchor = world.Spawn();
    anchor.Add<Health>(Health{.Points = 3});
    Entity ship = world.Spawn();
    ship.Add<Transform>(Transform{.Position = {4.0f, 5.0f}});
    ship.Add<Health>(Health{.Points = 6, .Regen = 0.5f});
    ship.Add<Link>(Link{.Target = anchor, .Marker = 1});
    ship.Add<Glow>(Glow{.Strength = 2.0f, .Age = 9.0f});
    ship.Add<PreviousTransform>(
        PreviousTransform{.Value = Transform{.Position = {1.0f, 1.0f}}, .Valid = true});

    const std::string snapshot = WorldToJson(world, registry);
    const std::string prefab = PrefabToJson(ship, registry);
    CHECK(snapshot.find("\"PreviousTransform\"") != std::string::npos);
    CHECK(snapshot.find("\"age\"") != std::string::npos);
    CHECK(prefab.find("PreviousTransform") == std::string::npos);
    CHECK(prefab.find("\"age\"") == std::string::npos);
    CHECK(prefab.find("\"strength\"") != std::string::npos);
    CHECK(prefab.find("emerald-prefab") != std::string::npos);

    LogCapture log;
    World destination;
    Entity kept = destination.Spawn();
    kept.Add<Health>(Health{.Points = 1});
    const Entity spawned = SpawnPrefab(destination, prefab, registry);
    CHECK(spawned.IsValid());
    CHECK(destination.GetCount() == 2);
    CHECK(kept.Get<Health>().Points == 1);
    CHECK(spawned.Has<Transform>());
    CHECK_NEAR(spawned.Get<Transform>().Position, Vec2(4.0f, 5.0f));
    CHECK(spawned.Get<Health>().Points == 6);
    CHECK_NEAR(spawned.Get<Glow>().Strength, 2.0f);
    CHECK(!spawned.Has<PreviousTransform>());
    CHECK(spawned.Get<Glow>().Age == 0.0f); // omitted: the default
    CHECK(!spawned.Get<Link>().Target.IsValid());
    CHECK(log.Contains("was cleared"));

    // A zero id is not a warning. The field is still cleared.
    LogCapture quiet;
    const char* zero = R"({
        "format": "emerald-prefab",
        "version": 1,
        "Link": { "target": 0, "marker": 8 }
    })";
    const Entity quietSpawn = SpawnPrefab(destination, zero, registry);
    CHECK(quietSpawn.IsValid() && !quietSpawn.Get<Link>().Target.IsValid());
    CHECK(!quiet.Contains("was cleared"));

    // Present in the file: ParseWorld and SpawnPrefab both accept a transient component.
    const char* withPrevious = R"({
        "format": "emerald-world",
        "version": 1,
        "entities": [{
            "PreviousTransform": { "position": [4, 5], "valid": true },
            "Glow": { "strength": 1, "age": 3 }
        }]
    })";
    const std::unique_ptr<World> accepted = ParseWorld(withPrevious, registry);
    CHECK(accepted && accepted->GetCount() == 1);
    bool saw = false;
    accepted->Each<PreviousTransform>([&](Entity entity, PreviousTransform& previous) {
        saw = true;
        CHECK(previous.Valid);
        CHECK_NEAR(previous.Value.Position, Vec2(4.0f, 5.0f));
        CHECK(entity.Get<Glow>().Age == 3.0f);
    });
    CHECK(saw);

    const char* prefabPrevious = R"({
        "format": "emerald-prefab",
        "version": 1,
        "PreviousTransform": { "position": [6, 7], "valid": true }
    })";
    const Entity fromFile = SpawnPrefab(destination, prefabPrevious, registry);
    CHECK(fromFile.Has<PreviousTransform>() && fromFile.Get<PreviousTransform>().Valid);
    CHECK_NEAR(fromFile.Get<PreviousTransform>().Value.Position, Vec2(6.0f, 7.0f));
}

TEST(ComponentRegistryAssetsNull)
{
    Ready();
    ComponentRegistry registry;
    RegisterEngineComponents(registry);

    const char* json = R"({
        "format": "emerald-world",
        "version": 1,
        "entities": [{
            "Transform": { "position": [3, 4] },
            "SpriteRenderer": {
                "image": { "path": "hero.json", "frame": "gem" },
                "layer": 3,
                "tint": [0.5, 0.25, 0.1, 1]
            },
            "Animator": {
                "animation": "walk",
                "atlas": "hero.json",
                "speed": 1.5,
                "playing": true,
                "finished": false
            }
        }]
    })";
    const std::unique_ptr<World> world = ParseWorld(json, registry); // Assets == nullptr
    CHECK(world && world->GetCount() == 1);
    bool saw = false;
    world->Each<SpriteRenderer>([&](Entity entity, SpriteRenderer& sprite) {
        saw = true;
        CHECK(sprite.Image.Source == nullptr);
        CHECK(sprite.Options.NormalMap == nullptr);
        CHECK(sprite.Layer == 3);
        CHECK_NEAR(sprite.Options.Tint, Vec4(0.5f, 0.25f, 0.1f, 1.0f));
        CHECK_NEAR(entity.Get<Transform>().Position, Vec2(3.0f, 4.0f));
        CHECK(entity.Has<Animator>());
        const Animator& animator = entity.Get<Animator>();
        CHECK(animator.GetAnimation() == nullptr);
        CHECK_NEAR(animator.GetSpeed(), 1.5f);
    });
    CHECK(saw);
}

TEST(ComponentRegistryDuplicates)
{
    Ready();
    ComponentRegistry registry;
    registry.Add<Health>("Health").Field("points", &Health::Points);
    registry.Add<Health>("HitPoints").Field("regen", &Health::Regen);
    registry.Add<Velocity>("Health");
    registry.AddTag<Frozen>("Health");
    CHECK(registry.GetComponents().size() == 1);
    CHECK(registry.Contains<Health>());
    CHECK(!registry.Contains<Velocity>());
    CHECK(!registry.Contains<Frozen>());
    CHECK(registry.Find("Health")->Fields.size() == 1);
    CHECK(registry.Find("Health")->Fields[0].Name == "points");
    CHECK(!registry.Find("HitPoints"));
    CHECK(&GetComponentRegistry() == &GetComponentRegistry());
}

TEST(ComponentRegistryRejectsBadDocuments)
{
    Ready();
    ComponentRegistry registry;
    RegisterSamples(registry);
    World world;
    const Entity kept = world.Spawn();
    CHECK(!ParseWorld("{ not json", registry));
    CHECK(!ParseWorld("[1, 2]", registry));
    CHECK(!ParseWorld(R"({ "format": "emerald-world", "version": 2, "entities": [] })", registry));
    CHECK(!ParseWorld(R"({ "format": "emerald-prefab", "version": 1 })", registry));
    CHECK(!SpawnPrefab(world, R"({ "format": "emerald-world", "version": 1, "entities": [] })",
                       registry));
    CHECK(world.GetCount() == 1 && kept.IsValid());
}

TEST(ComponentRegistryStringField)
{
    Ready();
    // std::string is standard-layout on libstdc++ and not on every other library. Field()
    // requires a standard-layout T, so the round trip runs only where that holds.
    if constexpr (std::is_standard_layout_v<Label>) {
        ComponentRegistry registry;
        registry.Add<Label>("Label").Field("text", &Label::Text).Field("count", &Label::Count);
        World world;
        Entity entity = world.Spawn();
        entity.Add<Label>(Label{.Text = "helm", .Count = 2});
        const std::unique_ptr<World> loaded = ParseWorld(WorldToJson(world, registry), registry);
        CHECK(loaded && loaded->GetCount() == 1);
        bool saw = false;
        loaded->Each<Label>([&](Entity, Label& label) {
            saw = true;
            CHECK(label.Text == "helm" && label.Count == 2);
        });
        CHECK(saw);
    }
}
