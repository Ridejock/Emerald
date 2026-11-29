// The entity inspector and the Edit widgets (ImGui builds only).

#include "Emerald/Editor/EntityInspector.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>

#include <imgui.h>

#include "EditorWindow.h"
#include "Emerald/Entity/Components.h"
#include "Emerald/Renderer/Renderer2D.h"

namespace Emerald {

// --- Edit widgets ---

namespace Edit {

bool Float(const char* label, f32& value, f32 min, f32 max)
{
    if (max > min)
        return ImGui::SliderFloat(label, &value, min, max, "%.3f");
    return ImGui::DragFloat(label, &value, 0.01f + std::abs(value) * 0.005f, 0.0f, 0.0f, "%.3f");
}

bool Int(const char* label, i32& value, i32 min, i32 max)
{
    if (max > min)
        return ImGui::SliderInt(label, &value, min, max);
    return ImGui::DragInt(label, &value);
}

bool Bool(const char* label, bool& value)
{
    return ImGui::Checkbox(label, &value);
}

bool Vector(const char* label, Vec2& value, f32 speed)
{
    return ImGui::DragFloat2(label, &value.x, speed, 0.0f, 0.0f, "%.2f");
}

bool Color(const char* label, Vec4& value)
{
    return ImGui::ColorEdit4(label, &value.x);
}

bool Angle(const char* label, f32& radians)
{
    return ImGui::SliderAngle(label, &radians, -360.0f, 360.0f);
}

bool Choice(const char* label, i32& index, std::span<const char* const> items)
{
    return ImGui::Combo(label, &index, items.data(), static_cast<i32>(items.size()));
}

void Text(std::string_view text)
{
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

} // namespace Edit

// --- The engine's components ---

EntityInspector::EntityInspector(ComponentRegistry& registry) : m_Registry(registry)
{
    RegisterEngineComponents(m_Registry);
    Add<Transform>("Transform", [](Transform& t) {
        Edit::Vector("Position", t.Position);
        Edit::Angle("Rotation", t.Rotation);
        Edit::Vector("Scale", t.Scale, 0.01f);
    });
    Add<Velocity>("Velocity", [](Velocity& v) {
        Edit::Vector("Linear", v.Linear);
        Edit::Float("Angular (rad/s)", v.Angular);
    });
    Add<SpriteRenderer>("SpriteRenderer", [](SpriteRenderer& s) {
        char size[64];
        std::snprintf(size, sizeof(size), "Image: %.0f x %.0f region%s",
                      static_cast<f64>(s.Image.Region.Size.x),
                      static_cast<f64>(s.Image.Region.Size.y),
                      s.Image.Source ? "" : " (no texture)");
        Edit::Text(size);
        Edit::Int("Layer", s.Layer);
        Edit::Color("Tint", s.Options.Tint);
        Edit::Vector("Scale", s.Options.Scale, 0.01f);
        Edit::Angle("Rotation", s.Options.Rotation);
        Edit::Vector("Origin", s.Options.Origin, 0.01f);
        Edit::Bool("Flip X", s.Options.FlipX);
        Edit::Bool("Flip Y", s.Options.FlipY);
        Edit::Bool("Pixel snap", s.Options.PixelSnap);
    });
    Add<Animator>("Animator", [](Animator& a) {
        const Animation* animation = a.GetAnimation();
        char line[128];
        std::snprintf(line, sizeof(line), "%s: frame %u of %zu, %u loops",
                      animation ? animation->Name.c_str() : "(none)", a.GetFrameIndex() + 1,
                      animation ? animation->Frames.size() : 0, a.GetLoopCount());
        Edit::Text(line);
        f32 speed = a.GetSpeed();
        if (Edit::Float("Speed", speed, 0.0f, 4.0f))
            a.SetSpeed(speed);
        bool playing = a.IsPlaying();
        if (Edit::Bool("Playing", playing)) {
            if (playing)
                a.Resume();
            else
                a.Stop();
        }
    });
    Add<Collider>("Collider", [](Collider& c) {
        static constexpr const char* kShapes[] = {"Circle", "Box"};
        i32 shape = static_cast<i32>(c.Shape);
        if (Edit::Choice("Shape", shape, kShapes))
            c.Shape = static_cast<ColliderShape>(shape);
        if (c.Shape == ColliderShape::Circle)
            Edit::Float("Radius", c.Radius);
        else
            Edit::Vector("Half size", c.HalfSize);
        Edit::Vector("Offset", c.Offset);
        char masks[64];
        std::snprintf(masks, sizeof(masks), "Layer 0x%08X  Mask 0x%08X", c.Layer, c.Mask);
        Edit::Text(masks);
    });
}

// --- Selection ---

Entity EntityInspector::SelectAt(World& world, Vec2 point, f32 radius)
{
    Entity best;
    f32 bestDistance = radius * radius;
    world.Each<Transform>([&](Entity e, const Transform& t) {
        const f32 d = LengthSquared(t.Position - point);
        if (d <= bestDistance) {
            bestDistance = d;
            best = e;
        }
    });
    m_Selected = best;
    return best;
}

void EntityInspector::DrawSelection(Renderer2D& r) const
{
    const Entity e = GetSelected();
    const Transform* t = e ? e.TryGet<Transform>() : nullptr;
    if (!t)
        return;
    Aabb box = Aabb::FromCenter(t->Position, Vec2(8.0f));
    if (const Collider* c = e.TryGet<Collider>())
        box = c->GetBounds(t->Position);
    const Vec2 pad(2.0f);
    r.DrawRect(box.Min - pad, box.Max - box.Min + pad * 2.0f, {1.0f, 0.85f, 0.2f, 1.0f});
}

void EntityInspector::BindDraw(std::string name, std::function<void(Entity)> draw)
{
    for (DrawBinding& binding : m_Draws) {
        if (binding.Name == name) {
            binding.Draw = std::move(draw);
            return;
        }
    }
    m_Draws.push_back({.Name = std::move(name), .Draw = std::move(draw)});
}

const EntityInspector::DrawBinding* EntityInspector::FindDraw(std::string_view name) const
{
    for (const DrawBinding& binding : m_Draws)
        if (binding.Name == name)
            return &binding;
    return nullptr;
}

namespace {

template <typename T> T ReadPod(const void* base, usize offset)
{
    T value{};
    std::memcpy(&value, static_cast<const u8*>(base) + offset, sizeof(T));
    return value;
}

template <typename T> void WritePod(void* base, usize offset, const T& value)
{
    std::memcpy(static_cast<u8*>(base) + offset, &value, sizeof(T));
}

i64 ReadEnum(const void* address, const FieldDesc& field)
{
    switch (field.EnumSize) {
    case 1: {
        u8 stored = 0;
        std::memcpy(&stored, address, 1);
        return field.EnumSigned ? static_cast<i8>(stored) : static_cast<i64>(stored);
    }
    case 2: {
        u16 stored = 0;
        std::memcpy(&stored, address, 2);
        return field.EnumSigned ? static_cast<i16>(stored) : static_cast<i64>(stored);
    }
    case 4: {
        u32 stored = 0;
        std::memcpy(&stored, address, 4);
        return field.EnumSigned ? static_cast<i32>(stored) : static_cast<i64>(stored);
    }
    case 8: {
        u64 stored = 0;
        std::memcpy(&stored, address, 8);
        return static_cast<i64>(stored);
    }
    default:
        return 0;
    }
}

void WriteEnum(void* address, const FieldDesc& field, i64 value)
{
    switch (field.EnumSize) {
    case 1: {
        const u8 stored = static_cast<u8>(value);
        std::memcpy(address, &stored, 1);
        break;
    }
    case 2: {
        const u16 stored = static_cast<u16>(value);
        std::memcpy(address, &stored, 2);
        break;
    }
    case 4: {
        const u32 stored = static_cast<u32>(value);
        std::memcpy(address, &stored, 4);
        break;
    }
    case 8: {
        const u64 stored = static_cast<u64>(value);
        std::memcpy(address, &stored, 8);
        break;
    }
    default:
        break;
    }
}

void DrawField(void* data, const FieldDesc& field)
{
    u8* address = static_cast<u8*>(data) + field.Offset;
    switch (field.Kind) {
    case FieldKind::Int: {
        i32 value = ReadPod<i32>(data, field.Offset);
        if (Edit::Int(field.Name.c_str(), value))
            WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::UInt: {
        u32 value = ReadPod<u32>(data, field.Offset);
        if (value <= static_cast<u32>(std::numeric_limits<i32>::max())) {
            i32 number = static_cast<i32>(value);
            if (Edit::Int(field.Name.c_str(), number) && number >= 0)
                WritePod(data, field.Offset, static_cast<u32>(number));
        } else {
            char line[64];
            std::snprintf(line, sizeof(line), "%s: %u", field.Name.c_str(), value);
            Edit::Text(line);
        }
        return;
    }
    case FieldKind::Float: {
        f32 value = ReadPod<f32>(data, field.Offset);
        const bool changed = field.Angle ? Edit::Angle(field.Name.c_str(), value)
                                         : Edit::Float(field.Name.c_str(), value);
        if (changed)
            WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::Bool: {
        bool value = ReadPod<bool>(data, field.Offset);
        if (Edit::Bool(field.Name.c_str(), value))
            WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::Vec2: {
        Vec2 value = ReadPod<Vec2>(data, field.Offset);
        if (Edit::Vector(field.Name.c_str(), value))
            WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::Vec3: {
        Vec3 value = ReadPod<Vec3>(data, field.Offset);
        const std::string x = field.Name + ".x";
        const std::string y = field.Name + ".y";
        const std::string z = field.Name + ".z";
        Edit::Float(x.c_str(), value.x);
        Edit::Float(y.c_str(), value.y);
        Edit::Float(z.c_str(), value.z);
        WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::Vec4: {
        Vec4 value = ReadPod<Vec4>(data, field.Offset);
        bool changed = false;
        if (field.Color) {
            changed = Edit::Color(field.Name.c_str(), value);
        } else {
            const std::string x = field.Name + ".x";
            const std::string y = field.Name + ".y";
            const std::string z = field.Name + ".z";
            const std::string w = field.Name + ".w";
            changed = Edit::Float(x.c_str(), value.x);
            changed = Edit::Float(y.c_str(), value.y) || changed;
            changed = Edit::Float(z.c_str(), value.z) || changed;
            changed = Edit::Float(w.c_str(), value.w) || changed;
        }
        if (changed)
            WritePod(data, field.Offset, value);
        return;
    }
    case FieldKind::String: {
        const std::string& text = *reinterpret_cast<std::string*>(address);
        Edit::Text(text.empty() ? std::string_view("(empty)") : std::string_view(text));
        return;
    }
    case FieldKind::Enum: {
        const i64 current = ReadEnum(address, field);
        if (field.Values.empty() || current < 0 ||
            static_cast<usize>(current) >= field.Values.size()) {
            Edit::Text(field.Name);
            return;
        }
        i32 index = static_cast<i32>(current);
        std::vector<const char*> items;
        items.reserve(field.Values.size());
        for (const std::string& name : field.Values)
            items.push_back(name.c_str());
        if (Edit::Choice(field.Name.c_str(), index, items) && index >= 0 &&
            static_cast<usize>(index) < field.Values.size())
            WriteEnum(address, field, index);
        return;
    }
    case FieldKind::Entity: {
        const Entity value = ReadPod<Entity>(data, field.Offset);
        char line[64];
        if (value.IsValid())
            std::snprintf(line, sizeof(line), "%s: %u", field.Name.c_str(), value.ToU32());
        else
            std::snprintf(line, sizeof(line), "%s: none", field.Name.c_str());
        Edit::Text(line);
        return;
    }
    case FieldKind::Sprite: {
        const Sprite sprite = ReadPod<Sprite>(data, field.Offset);
        Edit::Text(sprite.Source ? "texture" : "no texture");
        return;
    }
    case FieldKind::Texture: {
        const Texture* texture = ReadPod<const Texture*>(data, field.Offset);
        Edit::Text(texture ? "texture" : "no texture");
        return;
    }
    }
}

void DrawFields(Entity entity, const ComponentDesc& desc)
{
    if (!desc.Get)
        return;
    void* data = desc.Get(entity);
    if (!data)
        return;
    for (const FieldDesc& field : desc.Fields)
        DrawField(data, field);
}

} // namespace

std::vector<std::string_view> EntityInspector::GetComponentNames(Entity entity) const
{
    std::vector<std::string_view> names;
    if (!entity)
        return names;
    for (const ComponentDesc& component : m_Registry.GetComponents())
        if (component.Has && component.Has(entity))
            names.push_back(component.Name);
    return names;
}

bool EntityInspector::Inspect(Entity entity, std::string_view component) const
{
    if (!entity)
        return false;
    const ComponentDesc* desc = m_Registry.Find(component);
    if (!desc || !desc->Has || !desc->Has(entity))
        return false;
    if (const DrawBinding* draw = FindDraw(component); draw && draw->Draw)
        draw->Draw(entity);
    else
        DrawFields(entity, *desc);
    return true;
}

// --- The window ---

namespace {
// The entity's slot number, without the version bits ToU32 includes (#12, not #2097164).
u32 Index(Entity e)
{
    return static_cast<u32>(entt::to_entity(e.GetId()));
}
} // namespace

void EntityInspector::Show(World& world, const char* title)
{
    PlaceNextEditorWindow(ImVec2(360.0f, 520.0f), 410.0f);
    if (!ImGui::Begin(title)) {
        ImGui::End();
        return;
    }
    ShowList(world);
    ImGui::Separator();
    ShowSelected();
    ImGui::End();
}

void EntityInspector::ShowList(World& world)
{
    // The filter: every entity, or those with one registered component.
    const std::vector<ComponentDesc>& components = m_Registry.GetComponents();
    std::vector<const char*> filters{"(all)"};
    for (const ComponentDesc& component : components)
        filters.push_back(component.Name.c_str());
    ImGui::Combo("With", &m_Filter, filters.data(), static_cast<i32>(filters.size()));
    const ComponentDesc* only = m_Filter > 0 && m_Filter <= static_cast<i32>(components.size())
                                    ? &components[static_cast<usize>(m_Filter - 1)]
                                    : nullptr;

    m_Rows.clear();
    for (const entt::entity id : world.GetRegistry().view<entt::entity>()) {
        const Entity e = world.Wrap(id);
        if (e.IsValid() && (!only || (only->Has && only->Has(e))))
            m_Rows.push_back(id);
    }
    ImGui::Text("%zu entities", m_Rows.size());

    // Only the visible rows are built (the swarm has thousands).
    ImGui::BeginChild("list", ImVec2(0.0f, 180.0f), ImGuiChildFlags_Borders);
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<i32>(m_Rows.size()));
    while (clipper.Step()) {
        for (i32 row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row) {
            const Entity e = world.Wrap(m_Rows[static_cast<usize>(row)]);
            std::string label = "#" + std::to_string(Index(e)) + " ";
            for (const std::string_view name : GetComponentNames(e))
                label += " " + std::string(name);
            if (ImGui::Selectable(label.c_str(), e == m_Selected))
                m_Selected = e;
        }
    }
    ImGui::EndChild();
}

void EntityInspector::ShowSelected()
{
    const Entity e = GetSelected();
    if (!e) {
        ImGui::TextDisabled(m_Selected.GetWorld() ? "The selected entity is gone"
                                                  : "Select an entity in the list");
        return;
    }
    ImGui::Text("Entity #%u", Index(e));
    ImGui::SameLine();
    if (ImGui::SmallButton("Destroy")) {
        e.Destroy();
        return;
    }
    for (const ComponentDesc& component : m_Registry.GetComponents()) {
        if (!component.Has || !component.Has(e))
            continue;
        ImGui::PushID(component.Name.c_str());
        const bool open =
            ImGui::CollapsingHeader(component.Name.c_str(), ImGuiTreeNodeFlags_DefaultOpen |
                                                                ImGuiTreeNodeFlags_AllowOverlap);
        ImGui::SameLine(ImGui::GetContentRegionAvail().x - 50.0f);
        const bool remove = ImGui::SmallButton("Remove");
        if (open && !remove) {
            if (const DrawBinding* draw = FindDraw(component.Name); draw && draw->Draw)
                draw->Draw(e);
            else
                DrawFields(e, component);
        }
        if (remove && component.Remove)
            component.Remove(e);
        ImGui::PopID();
    }
    if (ImGui::CollapsingHeader("JSON")) {
        const std::string json = EntityToJson(e, m_Registry);
        ImGui::BeginChild("entity-json", ImVec2(0.0f, 140.0f), ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar);
        ImGui::TextUnformatted(json.c_str());
        ImGui::EndChild();
    }
}

} // namespace Emerald
