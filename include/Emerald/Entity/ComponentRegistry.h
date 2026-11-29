#pragma once

// A table of component types: a name, function pointers for Has / Add / Remove / Get, and a list
// of fields (name, type, byte offset). One table drives JSON world and prefab save/load, the
// generated entity inspector, and Has / Add / Remove by name. It is not a second ECS, and it is
// not SaveSystem: that stays the key/value .sav format. Worlds and prefabs are JSON, in the same
// family as particle effects.
//
//   ComponentRegistry registry;
//   registry.Add<Health>("Health")
//       .Field("points", &Health::Points)  // i32
//       .Field("regen", &Health::Regen);   // f32
//   registry.AddTag<Frozen>("Frozen");     // empty struct; JSON: "Frozen": {}
//   RegisterEngineComponents(registry);    // Transform, Velocity, Collider, sprites, ...
//
//   const std::string json = WorldToJson(world, registry);
//   std::unique_ptr<World> loaded = ParseWorld(json, registry);
//   Entity spawned = SpawnPrefab(world, prefab, registry);
//
// Field types: i32, u32, f32, bool, Vec2, Vec3, Vec4, std::string, enums (stored by name via
// .Values), Entity (stored as ToU32() and remapped when a world loads) and an asset (a path plus
// an optional atlas frame). .AsColor(), .AsAngle(), .Values(...) and .Transient() are hints on
// the last field. .AsAngle() only changes the inspector (the file still stores radians).
// .Transient() before any field marks the whole component, so its fields do not each need the
// hint: WorldToJson still writes it, a prefab leaves it out, and ParseWorld reads it when the
// file has it.
//
// The byte offset comes from a real T{}, never from a null pointer, so the padding MSVC reports
// as C4324 is part of the offset. Add<T> requires a default-constructible T (load default-
// constructs, then writes fields). Field also requires a non-empty standard-layout T. Tags go
// through AddTag. A duplicate name or a second Add of the same T is logged and ignored.
//
// nlohmann::json stays in the .cpp; this header does not include it. LoadContext::Assets ==
// nullptr leaves texture and animation pointers defaulted and still reads every other field, so
// a test needs no GPU. A missing file follows Assets (log and a placeholder). A texture Assets
// does not know, or a crop that is not a named atlas frame, is logged and omitted.
//
// Documents start with "format": "emerald-world" or "emerald-prefab", and "version": 1. Unknown
// fields are ignored, unknown components are logged and skipped, and a missing field keeps the
// default. "format", "version", "id" and "entities" are reserved names.
//
// GetComponentRegistry() is the process-wide table, in the same spirit as GetTweaks(). A game or
// a test can own a registry instead, so types do not leak from one scene into the next.
// World::Doomed (the private flush tag) is never registered.

#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "Emerald/Core/Defines.h"
#include "Emerald/Entity/World.h"
#include "Emerald/Math/Vec2.h"
#include "Emerald/Math/Vec3.h"
#include "Emerald/Math/Vec4.h"
#include "Emerald/Renderer/Sprite.h"

namespace Emerald {

class Assets;
class Texture;
class ComponentJson; // the .cpp: binds FieldReader / FieldWriter to one JSON object

// What a field stores. The inspector uses Color and Angle as widget hints; the file stores the
// raw value either way (a Vec4 array, radians).
enum class FieldKind : u8 {
    Int,
    UInt,
    Float,
    Bool,
    Vec2,
    Vec3,
    Vec4,
    String,
    Enum,
    Entity,
    Sprite,  // path + optional atlas frame, applied to a Sprite
    Texture, // path, applied to a const Texture*
};

struct FieldDesc {
    std::string Name;
    FieldKind Kind = FieldKind::Int;
    usize Offset = 0;
    bool Transient = false;
    bool Color = false;
    bool Angle = false;
    u8 EnumSize = 0; // sizeof the enum, when Kind is Enum
    bool EnumSigned = false;
    std::vector<std::string> Values; // enum names, in value order from 0
};

// Passed to load and (optionally) to save. Assets == nullptr: asset fields stay defaulted on
// load and are omitted on save. The pointers a load writes are the asset manager's objects, so
// they stay valid only while something keeps those assets loaded (a handle the game already
// holds, or until Assets::Update unloads an unused one).
struct LoadContext {
    // Qualified so the member can be named Assets (load.Assets) without hiding the type.
    ::Emerald::Assets* Assets = nullptr;
};

// Writes one component's JSON object. Custom hooks (Animator) use this; Field() does not need to.
class FieldWriter {
public:
    void Int(std::string_view key, i32 value);
    void UInt(std::string_view key, u32 value);
    void Float(std::string_view key, f32 value);
    void Bool(std::string_view key, bool value);
    void String(std::string_view key, std::string_view value);
    void Vec2(std::string_view key, const Emerald::Vec2& value);
    void Vec3(std::string_view key, const Emerald::Vec3& value);
    void Vec4(std::string_view key, const Emerald::Vec4& value);

private:
    friend class ComponentJson;
    explicit FieldWriter(void* json) : m_Json(json) {}
    void* m_Json = nullptr;
};

// Reads one component's JSON object. A missing key leaves `out` unchanged and returns false. A
// value of the wrong kind is logged and also returns false.
class FieldReader {
public:
    [[nodiscard]] bool Has(std::string_view key) const;
    [[nodiscard]] bool TryInt(std::string_view key, i32& out) const;
    [[nodiscard]] bool TryUInt(std::string_view key, u32& out) const;
    [[nodiscard]] bool TryFloat(std::string_view key, f32& out) const;
    [[nodiscard]] bool TryBool(std::string_view key, bool& out) const;
    [[nodiscard]] bool TryString(std::string_view key, std::string& out) const;
    [[nodiscard]] bool TryVec2(std::string_view key, Vec2& out) const;
    [[nodiscard]] bool TryVec3(std::string_view key, Vec3& out) const;
    [[nodiscard]] bool TryVec4(std::string_view key, Vec4& out) const;

private:
    friend class ComponentJson;
    FieldReader(const void* json, std::string_view source, std::string_view component)
        : m_Json(json), m_Source(source), m_Component(component)
    {
    }
    const void* m_Json = nullptr;
    std::string_view m_Source;
    std::string_view m_Component;
};

// Custom components (Animator: private state, an Animation*, callbacks). Entity fields registered
// with Field() are remapped by ParseWorld; a custom hook sees the JSON itself and is not.
using ComponentWriteFn = void (*)(const void* component, FieldWriter& writer,
                                  const LoadContext& load);
using ComponentReadFn = void (*)(void* component, const FieldReader& reader,
                                 const LoadContext& load);

// One registered component. Has / Add / Remove / Get are one-line thunks, not std::function.
// Write / Read are set by Custom(); when Write is set, JSON uses it instead of Fields.
struct ComponentDesc {
    std::string Name;
    u32 TypeId = 0;
    bool Transient = false;
    bool Tag = false;
    std::vector<FieldDesc> Fields;
    bool (*Has)(Entity entity) = nullptr;
    void (*Add)(Entity entity) = nullptr;
    void (*Remove)(Entity entity) = nullptr;
    void* (*Get)(Entity entity) = nullptr;
    ComponentWriteFn Write = nullptr;
    ComponentReadFn Read = nullptr;
};

class ComponentRegistry {
public:
    template <typename T> class Builder {
    public:
        // A direct member, or a leaf inside one nested standard-layout member (not a walker).
        template <typename M> Builder& Field(std::string_view name, M T::*member);
        template <typename M, typename L>
        Builder& Field(std::string_view name, M T::*member, L M::*leaf);

        // A Sprite (path + optional frame) or a const Texture* (path). Same nesting as Field.
        template <typename M> Builder& Asset(std::string_view name, M T::*member);
        template <typename M, typename L>
        Builder& Asset(std::string_view name, M T::*member, L M::*leaf);

        Builder& AsColor();
        Builder& AsAngle();
        Builder& Values(std::initializer_list<const char*> names);
        // Before any field: the whole component. After a field: that field only.
        Builder& Transient();
        Builder& Custom(ComponentWriteFn write, ComponentReadFn read);

    private:
        friend class ComponentRegistry;
        static constexpr usize Inactive = static_cast<usize>(-1);
        Builder(ComponentRegistry& registry, usize index) : m_Registry(&registry), m_Index(index) {}
        [[nodiscard]] bool Live() const { return m_Registry && m_Index != Inactive; }

        ComponentRegistry* m_Registry = nullptr;
        usize m_Index = Inactive;
    };

    // Default-constructible, non-empty T. A second Add<T>, or a name already in use, is logged
    // and ignored: the returned builder then does nothing.
    template <typename T> Builder<T> Add(std::string name);
    template <typename T> void AddTag(std::string name);

    template <typename T> [[nodiscard]] bool Contains() const { return Find<T>() != nullptr; }
    template <typename T> [[nodiscard]] const ComponentDesc* Find() const;
    [[nodiscard]] const ComponentDesc* Find(std::string_view name) const;
    [[nodiscard]] const std::vector<ComponentDesc>& GetComponents() const { return m_Components; }

private:
    template <typename T, typename M> static usize OffsetOf(M T::*member);
    template <typename M> static FieldKind KindOf();
    template <typename M> static FieldKind AssetKind();

    template <typename T> static bool HasThunk(Entity entity) { return entity.Has<T>(); }
    template <typename T> static void AddThunk(Entity entity) { entity.Add<T>(); }
    template <typename T> static void RemoveThunk(Entity entity) { entity.Remove<T>(); }
    template <typename T> static void* GetThunk(Entity entity)
    {
        // EnTT's get<T>() is void for an empty tag: there is no object to point at.
        if constexpr (std::is_empty_v<T>)
            return nullptr;
        else
            return entity.Has<T>() ? static_cast<void*>(&entity.Get<T>()) : nullptr;
    }

    static u32 NextComponentTypeId()
    {
        static u32 next = 1;
        return next++;
    }
    template <typename T> static u32 ComponentTypeId()
    {
        static const u32 id = NextComponentTypeId();
        return id;
    }

    void PushField(usize index, FieldDesc field);
    void HintColor(usize index);
    void HintAngle(usize index);
    void HintValues(usize index, std::vector<std::string> values);
    void HintTransient(usize index);
    void HintCustom(usize index, ComponentWriteFn write, ComponentReadFn read);
    [[nodiscard]] static bool ReservedName(std::string_view name);
    static void Warn(std::string_view message);

    std::vector<ComponentDesc> m_Components;
};

// The process-wide registry. Empty until something registers into it.
[[nodiscard]] ComponentRegistry& GetComponentRegistry();

// Transform, Velocity, PreviousTransform (the whole component is transient), SpriteRenderer,
// Collider and Animator. A second call fills only what is missing. World::Doomed is not here.
void RegisterEngineComponents(ComponentRegistry& registry);

// A mid-run snapshot: every living entity, transient fields included. `load.Assets` supplies
// texture and animation paths; null omits those fields.
[[nodiscard]] std::string WorldToJson(const World& world, const ComponentRegistry& registry,
                                      const LoadContext& load = {});
// The same snapshot for one entity (an emerald-world document with one entry). Invalid: an
// empty entity list.
[[nodiscard]] std::string EntityToJson(Entity entity, const ComponentRegistry& registry,
                                       const LoadContext& load = {});
// One entity, format "emerald-prefab". Transient fields and components are omitted. Entity
// fields are still written; SpawnPrefab clears them.
[[nodiscard]] std::string PrefabToJson(Entity entity, const ComponentRegistry& registry,
                                       const LoadContext& load = {});

// A fresh world, or null when the text is not an emerald-world of version 1 (broken JSON, the
// wrong format, a different version, or "entities" not an array). World is not returned by
// value: an Entity stores the World's address, so World does not move. Spawned into that new
// world, then every Entity field is remapped from the file's ids. A missing or dangling id
// becomes a default Entity (there is no Entity::Null; Entity{} is already invalid).
[[nodiscard]] std::unique_ptr<World> ParseWorld(std::string_view json, ComponentRegistry& registry,
                                                const LoadContext& load = {},
                                                std::string_view source = "(text)");

// Spawns one entity into `world` from an emerald-prefab document. An invalid Entity (and nothing
// is spawned) when the document is rejected. Every Entity field is cleared. A non-zero id is
// logged: a prefab must not point at an outside entity. The game sets a target after spawn.
[[nodiscard]] Entity SpawnPrefab(World& world, std::string_view json, ComponentRegistry& registry,
                                 const LoadContext& load = {}, std::string_view source = "(text)");

// --- Templates ---

template <typename T, typename M> usize ComponentRegistry::OffsetOf(M T::*member)
{
    // A real object, not (T*)nullptr->*member and not offsetof on the pointer-to-member. The
    // subtraction is the member's byte offset, including padding inside T.
    static_assert(std::is_standard_layout_v<T>, "Field: T must be a standard-layout type");
    static_assert(std::is_default_constructible_v<T>, "Field: T must be default constructible");
    T dummy{};
    return static_cast<usize>(reinterpret_cast<const u8*>(&(dummy.*member)) -
                              reinterpret_cast<const u8*>(&dummy));
}

template <typename M> FieldKind ComponentRegistry::KindOf()
{
    using Type = std::remove_cv_t<M>;
    if constexpr (std::is_same_v<Type, i32>)
        return FieldKind::Int;
    else if constexpr (std::is_same_v<Type, u32>)
        return FieldKind::UInt;
    else if constexpr (std::is_same_v<Type, f32>)
        return FieldKind::Float;
    else if constexpr (std::is_same_v<Type, bool>)
        return FieldKind::Bool;
    else if constexpr (std::is_same_v<Type, Vec2>)
        return FieldKind::Vec2;
    else if constexpr (std::is_same_v<Type, Vec3>)
        return FieldKind::Vec3;
    else if constexpr (std::is_same_v<Type, Vec4>)
        return FieldKind::Vec4;
    else if constexpr (std::is_same_v<Type, std::string>)
        return FieldKind::String;
    else if constexpr (std::is_same_v<Type, Entity>)
        return FieldKind::Entity;
    else if constexpr (std::is_enum_v<Type>)
        return FieldKind::Enum;
    else {
        static_assert(sizeof(M) == 0, "Field: unsupported type");
        return FieldKind::Int;
    }
}

template <typename M> FieldKind ComponentRegistry::AssetKind()
{
    using Type = std::remove_cv_t<M>;
    if constexpr (std::is_same_v<Type, Sprite>)
        return FieldKind::Sprite;
    else if constexpr (std::is_same_v<Type, const Texture*>)
        return FieldKind::Texture;
    else {
        static_assert(sizeof(M) == 0, "Asset: member must be a Sprite or a const Texture*");
        return FieldKind::Sprite;
    }
}

template <typename T>
template <typename M>
ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Field(std::string_view name,
                                                                    M T::*member)
{
    static_assert(!std::is_empty_v<T>, "Field: use AddTag for an empty struct");
    if (!Live())
        return *this;
    FieldDesc field;
    field.Name = std::string(name);
    field.Kind = KindOf<M>();
    field.Offset = OffsetOf(member);
    if constexpr (std::is_enum_v<std::remove_cv_t<M>>) {
        static_assert(sizeof(M) == 1 || sizeof(M) == 2 || sizeof(M) == 4 || sizeof(M) == 8,
                      "Field: an enum must be 1, 2, 4 or 8 bytes");
        field.EnumSize = static_cast<u8>(sizeof(M));
        field.EnumSigned = std::is_signed_v<std::underlying_type_t<std::remove_cv_t<M>>>;
    }
    m_Registry->PushField(m_Index, std::move(field));
    return *this;
}

template <typename T>
template <typename M, typename L>
ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Field(std::string_view name,
                                                                    M T::*member, L M::*leaf)
{
    static_assert(!std::is_empty_v<T>, "Field: use AddTag for an empty struct");
    static_assert(std::is_standard_layout_v<M>, "Field: the nested type must be standard-layout");
    if (!Live())
        return *this;
    FieldDesc field;
    field.Name = std::string(name);
    field.Kind = KindOf<L>();
    // The two offsets add, including padding between the outer member and the leaf.
    field.Offset = OffsetOf(member) + OffsetOf(leaf);
    if constexpr (std::is_enum_v<std::remove_cv_t<L>>) {
        static_assert(sizeof(L) == 1 || sizeof(L) == 2 || sizeof(L) == 4 || sizeof(L) == 8,
                      "Field: an enum must be 1, 2, 4 or 8 bytes");
        field.EnumSize = static_cast<u8>(sizeof(L));
        field.EnumSigned = std::is_signed_v<std::underlying_type_t<std::remove_cv_t<L>>>;
    }
    m_Registry->PushField(m_Index, std::move(field));
    return *this;
}

template <typename T>
template <typename M>
ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Asset(std::string_view name,
                                                                    M T::*member)
{
    if (!Live())
        return *this;
    FieldDesc field;
    field.Name = std::string(name);
    field.Kind = AssetKind<M>();
    field.Offset = OffsetOf(member);
    m_Registry->PushField(m_Index, std::move(field));
    return *this;
}

template <typename T>
template <typename M, typename L>
ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Asset(std::string_view name,
                                                                    M T::*member, L M::*leaf)
{
    static_assert(std::is_standard_layout_v<M>, "Asset: the nested type must be standard-layout");
    if (!Live())
        return *this;
    FieldDesc field;
    field.Name = std::string(name);
    field.Kind = AssetKind<L>();
    field.Offset = OffsetOf(member) + OffsetOf(leaf);
    m_Registry->PushField(m_Index, std::move(field));
    return *this;
}

template <typename T> ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::AsColor()
{
    if (Live())
        m_Registry->HintColor(m_Index);
    return *this;
}

template <typename T> ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::AsAngle()
{
    if (Live())
        m_Registry->HintAngle(m_Index);
    return *this;
}

template <typename T>
ComponentRegistry::Builder<T>&
ComponentRegistry::Builder<T>::Values(std::initializer_list<const char*> names)
{
    if (!Live())
        return *this;
    std::vector<std::string> values;
    values.reserve(names.size());
    for (const char* name : names)
        if (name)
            values.emplace_back(name);
    m_Registry->HintValues(m_Index, std::move(values));
    return *this;
}

template <typename T> ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Transient()
{
    if (Live())
        m_Registry->HintTransient(m_Index);
    return *this;
}

template <typename T>
ComponentRegistry::Builder<T>& ComponentRegistry::Builder<T>::Custom(ComponentWriteFn write,
                                                                     ComponentReadFn read)
{
    if (Live())
        m_Registry->HintCustom(m_Index, write, read);
    return *this;
}

template <typename T> ComponentRegistry::Builder<T> ComponentRegistry::Add(std::string name)
{
    static_assert(std::is_default_constructible_v<T>,
                  "ComponentRegistry::Add: T must be default constructible");
    static_assert(!std::is_empty_v<T>, "ComponentRegistry::Add: use AddTag for an empty struct");
    if (ReservedName(name)) {
        Warn("component name '" + name + "' is reserved; ignored");
        return Builder<T>(*this, Builder<T>::Inactive);
    }
    if (const ComponentDesc* existing = Find<T>()) {
        Warn("type is already registered as '" + existing->Name + "'; ignoring '" + name + "'");
        return Builder<T>(*this, Builder<T>::Inactive);
    }
    if (Find(name)) {
        Warn("component '" + name + "' is already registered; ignored");
        return Builder<T>(*this, Builder<T>::Inactive);
    }
    ComponentDesc desc;
    desc.Name = std::move(name);
    desc.TypeId = ComponentTypeId<T>();
    desc.Has = &HasThunk<T>;
    desc.Add = &AddThunk<T>;
    desc.Remove = &RemoveThunk<T>;
    desc.Get = &GetThunk<T>;
    m_Components.push_back(std::move(desc));
    return Builder<T>(*this, m_Components.size() - 1);
}

template <typename T> void ComponentRegistry::AddTag(std::string name)
{
    static_assert(std::is_empty_v<T>, "ComponentRegistry::AddTag: T must be an empty struct");
    static_assert(std::is_default_constructible_v<T>,
                  "ComponentRegistry::AddTag: T must be default constructible");
    if (ReservedName(name)) {
        Warn("component name '" + name + "' is reserved; ignored");
        return;
    }
    if (const ComponentDesc* existing = Find<T>()) {
        Warn("type is already registered as '" + existing->Name + "'; ignoring '" + name + "'");
        return;
    }
    if (Find(name)) {
        Warn("component '" + name + "' is already registered; ignored");
        return;
    }
    ComponentDesc desc;
    desc.Name = std::move(name);
    desc.TypeId = ComponentTypeId<T>();
    desc.Tag = true;
    desc.Has = &HasThunk<T>;
    desc.Add = &AddThunk<T>;
    desc.Remove = &RemoveThunk<T>;
    desc.Get = &GetThunk<T>;
    m_Components.push_back(std::move(desc));
}

template <typename T> const ComponentDesc* ComponentRegistry::Find() const
{
    const u32 id = ComponentTypeId<T>();
    for (const ComponentDesc& desc : m_Components)
        if (desc.TypeId == id)
            return &desc;
    return nullptr;
}

} // namespace Emerald
