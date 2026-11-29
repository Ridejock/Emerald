// Component registry and world / prefab JSON. nlohmann::json stays in this file.

#include "Emerald/Entity/ComponentRegistry.h"

#include <algorithm>
#include <cstring>
#include <exception>
#include <limits>
#include <map>
#include <optional>
#include <utility>

#include <nlohmann/json.hpp>

#include "Emerald/Assets/Assets.h"
#include "Emerald/Core/Log.h"
#include "Emerald/Entity/Components.h"
#include "Emerald/Renderer/Texture.h"
#include "Emerald/Renderer/TextureAtlas.h"

namespace Emerald {

class ComponentJson {
public:
    static FieldWriter Writer(void* json) { return FieldWriter(json); }
    static FieldReader Reader(const void* json, std::string_view source, std::string_view component)
    {
        return FieldReader(json, source, component);
    }
};

namespace {

using Json = nlohmann::ordered_json;

constexpr i32 kVersion = 1;
constexpr const char* kWorldFormat = "emerald-world";
constexpr const char* kPrefabFormat = "emerald-prefab";

// Engine components the registry reflects. Animator is a class (Custom, not Field).
static_assert(std::is_standard_layout_v<Transform>);
static_assert(std::is_standard_layout_v<Velocity>);
static_assert(std::is_standard_layout_v<PreviousTransform>);
static_assert(std::is_standard_layout_v<SpriteRenderer>);
static_assert(std::is_standard_layout_v<SpriteOptions>);
static_assert(std::is_standard_layout_v<Collider>);
static_assert(std::is_trivially_copyable_v<Entity>);
static_assert(std::is_trivially_copyable_v<Sprite>);

Json* AsJson(void* json)
{
    return static_cast<Json*>(json);
}
const Json* AsJson(const void* json)
{
    return static_cast<const Json*>(json);
}

bool Structural(std::string_view key)
{
    return key == "format" || key == "version" || key == "id" || key == "entities";
}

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

std::string* StringAt(void* base, usize offset)
{
    return reinterpret_cast<std::string*>(static_cast<u8*>(base) + offset);
}
const std::string* StringAt(const void* base, usize offset)
{
    return reinterpret_cast<const std::string*>(static_cast<const u8*>(base) + offset);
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
        return field.EnumSigned ? static_cast<i64>(stored) : static_cast<i64>(stored);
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

std::optional<u32> ReadU32(const Json& value)
{
    if (value.is_number_unsigned()) {
        const u64 number = value.get<u64>();
        if (number > std::numeric_limits<u32>::max())
            return std::nullopt;
        return static_cast<u32>(number);
    }
    if (value.is_number_integer()) {
        const i64 number = value.get<i64>();
        if (number < 0 || static_cast<u64>(number) > std::numeric_limits<u32>::max())
            return std::nullopt;
        return static_cast<u32>(number);
    }
    return std::nullopt;
}

std::optional<i32> ReadI32(const Json& value)
{
    if (!value.is_number_integer())
        return std::nullopt;
    const i64 number = value.get<i64>();
    if (number < std::numeric_limits<i32>::min() || number > std::numeric_limits<i32>::max())
        return std::nullopt;
    return static_cast<i32>(number);
}

// Entity stores a World*. Serialization only reads through it.
std::vector<Entity> LivingEntities(const World& world)
{
    World& live = const_cast<World&>(world);
    std::vector<Entity> entities;
    for (const entt::entity id : world.GetRegistry().view<entt::entity>()) {
        const Entity entity = live.Wrap(id);
        if (entity.IsValid())
            entities.push_back(entity);
    }
    std::sort(entities.begin(), entities.end(),
              [](Entity a, Entity b) { return a.ToU32() < b.ToU32(); });
    return entities;
}

bool HeaderOk(const Json& root, const char* format, std::string_view source, const char* label)
{
    if (root.is_discarded() || !root.is_object()) {
        EM_CORE_ERROR("{} {}: not a JSON object", label, source);
        return false;
    }
    const auto formatIt = root.find("format");
    if (formatIt == root.end() || !formatIt->is_string() ||
        formatIt->get<std::string>() != format) {
        EM_CORE_ERROR("{} {}: \"format\" must be \"{}\"", label, source, format);
        return false;
    }
    const auto versionIt = root.find("version");
    if (versionIt == root.end() || !versionIt->is_number_integer() ||
        versionIt->get<i32>() != kVersion) {
        EM_CORE_ERROR("{} {}: \"version\" must be {}", label, source, kVersion);
        return false;
    }
    return true;
}

struct Io {
    const ComponentRegistry& Registry;
    const LoadContext& Load;
    std::string_view Source;
    const char* Label = "World";
    bool Prefab = false;
};

// --- Field reader / writer ---

const Json* FindKey(const void* json, std::string_view key)
{
    const Json* object = AsJson(json);
    if (!object || !object->is_object())
        return nullptr;
    const auto it = object->find(key);
    return it == object->end() ? nullptr : &*it;
}

} // namespace

void FieldWriter::Int(std::string_view key, i32 value)
{
    (*AsJson(m_Json))[std::string(key)] = value;
}
void FieldWriter::UInt(std::string_view key, u32 value)
{
    (*AsJson(m_Json))[std::string(key)] = value;
}
void FieldWriter::Float(std::string_view key, f32 value)
{
    (*AsJson(m_Json))[std::string(key)] = value;
}
void FieldWriter::Bool(std::string_view key, bool value)
{
    (*AsJson(m_Json))[std::string(key)] = value;
}
void FieldWriter::String(std::string_view key, std::string_view value)
{
    (*AsJson(m_Json))[std::string(key)] = std::string(value);
}
void FieldWriter::Vec2(std::string_view key, const Emerald::Vec2& value)
{
    (*AsJson(m_Json))[std::string(key)] = Json::array({value.x, value.y});
}
void FieldWriter::Vec3(std::string_view key, const Emerald::Vec3& value)
{
    (*AsJson(m_Json))[std::string(key)] = Json::array({value.x, value.y, value.z});
}
void FieldWriter::Vec4(std::string_view key, const Emerald::Vec4& value)
{
    (*AsJson(m_Json))[std::string(key)] = Json::array({value.x, value.y, value.z, value.w});
}

namespace {

void WrongKind(std::string_view source, std::string_view component, std::string_view key,
               const char* expected)
{
    EM_CORE_WARN("World {}: {}.{} must be {}; ignored", source, component, key, expected);
}

} // namespace

bool FieldReader::Has(std::string_view key) const
{
    return FindKey(m_Json, key) != nullptr;
}

bool FieldReader::TryInt(std::string_view key, i32& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    if (const std::optional<i32> number = ReadI32(*value)) {
        out = *number;
        return true;
    }
    WrongKind(m_Source, m_Component, key, "a whole number");
    return false;
}

bool FieldReader::TryUInt(std::string_view key, u32& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    if (const std::optional<u32> number = ReadU32(*value)) {
        out = *number;
        return true;
    }
    WrongKind(m_Source, m_Component, key, "a whole number >= 0");
    return false;
}

bool FieldReader::TryFloat(std::string_view key, f32& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    if (!value->is_number()) {
        WrongKind(m_Source, m_Component, key, "a number");
        return false;
    }
    out = value->get<f32>();
    return true;
}

bool FieldReader::TryBool(std::string_view key, bool& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    if (!value->is_boolean()) {
        WrongKind(m_Source, m_Component, key, "true or false");
        return false;
    }
    out = value->get<bool>();
    return true;
}

bool FieldReader::TryString(std::string_view key, std::string& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    if (!value->is_string()) {
        WrongKind(m_Source, m_Component, key, "a string");
        return false;
    }
    out = value->get<std::string>();
    return true;
}

namespace {

bool ReadFloats(const Json& value, f32* out, usize count, bool allowShortVec4)
{
    const usize min = allowShortVec4 ? count - 1 : count;
    if (!value.is_array() || value.size() < min || value.size() > count)
        return false;
    for (usize i = 0; i < value.size(); ++i) {
        if (!value[i].is_number())
            return false;
        out[i] = value[i].get<f32>();
    }
    if (value.size() == count - 1)
        out[count - 1] = 1.0f; // Vec4 with no alpha: opaque, same as a particle color
    return true;
}

} // namespace

bool FieldReader::TryVec2(std::string_view key, Vec2& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    f32 pair[2] = {out.x, out.y};
    if (!ReadFloats(*value, pair, 2, false)) {
        WrongKind(m_Source, m_Component, key, "[x, y]");
        return false;
    }
    out = {pair[0], pair[1]};
    return true;
}

bool FieldReader::TryVec3(std::string_view key, Vec3& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    f32 xyz[3] = {out.x, out.y, out.z};
    if (!ReadFloats(*value, xyz, 3, false)) {
        WrongKind(m_Source, m_Component, key, "[x, y, z]");
        return false;
    }
    out = {xyz[0], xyz[1], xyz[2]};
    return true;
}

bool FieldReader::TryVec4(std::string_view key, Vec4& out) const
{
    const Json* value = FindKey(m_Json, key);
    if (!value)
        return false;
    f32 rgba[4] = {out.x, out.y, out.z, out.w};
    if (!ReadFloats(*value, rgba, 4, true)) {
        WrongKind(m_Source, m_Component, key, "[x, y, z] or [x, y, z, w]");
        return false;
    }
    out = {rgba[0], rgba[1], rgba[2], rgba[3]};
    return true;
}

namespace {

// --- Assets ---

bool ReadAssetJson(const Json& value, std::string& path, std::string& frame, const Io& io,
                   std::string_view field)
{
    if (value.is_string()) {
        path = value.get<std::string>();
        return true;
    }
    if (!value.is_object()) {
        EM_CORE_WARN("{} {}: '{}' must be a path or {{\"path\", \"frame\"}}; ignored", io.Label,
                     io.Source, field);
        return false;
    }
    if (value.contains("path")) {
        if (!value["path"].is_string()) {
            EM_CORE_WARN("{} {}: '{}.path' must be a string; ignored", io.Label, io.Source, field);
            return false;
        }
        path = value["path"].get<std::string>();
    }
    if (value.contains("frame")) {
        if (!value["frame"].is_string()) {
            EM_CORE_WARN("{} {}: '{}.frame' must be a string; ignored", io.Label, io.Source, field);
            return false;
        }
        frame = value["frame"].get<std::string>();
    }
    return true;
}

void ApplySprite(Sprite& sprite, const std::string& path, const std::string& frame, Assets& assets)
{
    if (path.empty())
        return;
    if (!frame.empty()) {
        // Dropped at the end of this function. The sprite keeps the texture pointer; it stays
        // valid while the game (or anyone) still holds the atlas, or until Assets::Update.
        const AssetHandle<TextureAtlas> atlas = assets.Load<TextureAtlas>(path);
        sprite = atlas->Get(frame);
        return;
    }
    const AssetHandle<Texture> texture = assets.Load<Texture>(path);
    sprite = Sprite::FromTexture(texture.Get());
}

void ApplyTexture(const Texture*& out, const std::string& path, const std::string& frame,
                  Assets& assets)
{
    if (path.empty())
        return;
    if (!frame.empty()) {
        const AssetHandle<TextureAtlas> atlas = assets.Load<TextureAtlas>(path);
        out = &atlas->GetTexture();
        return;
    }
    const AssetHandle<Texture> texture = assets.Load<Texture>(path);
    out = &texture.Get();
}

std::string MatchingFrame(const TextureAtlas& atlas, const TextureRegion& region)
{
    for (const auto& [name, candidate] : atlas.GetRegions())
        if (candidate.Position == region.Position && candidate.Size == region.Size)
            return name;
    return {};
}

bool WholeTexture(const Texture& texture, const TextureRegion& region)
{
    return region.Position == Vec2(0.0f) && region.Size == texture.GetSize();
}

// True when the key was written. A missing or unnamed texture is omitted (logged when Assets
// was asked and did not know it).
bool WriteField(Json& object, const FieldDesc& field, const void* data, const LoadContext& load)
{
    const auto key = field.Name;
    switch (field.Kind) {
    case FieldKind::Int:
        object[key] = ReadPod<i32>(data, field.Offset);
        return true;
    case FieldKind::UInt:
        object[key] = ReadPod<u32>(data, field.Offset);
        return true;
    case FieldKind::Float:
        object[key] = ReadPod<f32>(data, field.Offset);
        return true;
    case FieldKind::Bool:
        object[key] = ReadPod<bool>(data, field.Offset);
        return true;
    case FieldKind::Vec2: {
        const Vec2 value = ReadPod<Vec2>(data, field.Offset);
        object[key] = Json::array({value.x, value.y});
        return true;
    }
    case FieldKind::Vec3: {
        const Vec3 value = ReadPod<Vec3>(data, field.Offset);
        object[key] = Json::array({value.x, value.y, value.z});
        return true;
    }
    case FieldKind::Vec4: {
        const Vec4 value = ReadPod<Vec4>(data, field.Offset);
        object[key] = Json::array({value.x, value.y, value.z, value.w});
        return true;
    }
    case FieldKind::String:
        object[key] = *StringAt(data, field.Offset);
        return true;
    case FieldKind::Enum: {
        if (field.Values.empty()) {
            EM_CORE_WARN("Component registry: enum '{}' has no .Values(); omitted", field.Name);
            return false;
        }
        const i64 value = ReadEnum(static_cast<const u8*>(data) + field.Offset, field);
        if (value < 0 || static_cast<usize>(value) >= field.Values.size()) {
            EM_CORE_WARN("Component registry: enum '{}' value {} is outside .Values(); omitted",
                         field.Name, value);
            return false;
        }
        object[key] = field.Values[static_cast<usize>(value)];
        return true;
    }
    case FieldKind::Entity: {
        const Entity value = ReadPod<Entity>(data, field.Offset);
        if (!value.IsValid())
            object[key] = nullptr;
        else
            object[key] = value.ToU32();
        return true;
    }
    case FieldKind::Sprite: {
        const Sprite sprite = ReadPod<Sprite>(data, field.Offset);
        if (!sprite.Source || !load.Assets)
            return false;
        const std::optional<TextureLocation> found = load.Assets->FindTexture(sprite.Source);
        if (!found) {
            EM_CORE_WARN("Component registry: texture for '{}' is not a loaded asset; omitted",
                         field.Name);
            return false;
        }
        if (found->Atlas) {
            const std::string frame = MatchingFrame(*found->Atlas, sprite.Region);
            if (frame.empty()) {
                EM_CORE_WARN("Component registry: '{}' is a crop of '{}' that is not a named "
                             "frame; omitted",
                             field.Name, found->Path);
                return false;
            }
            Json asset = Json::object();
            asset["path"] = found->Path;
            asset["frame"] = frame;
            object[key] = std::move(asset);
            return true;
        }
        if (!WholeTexture(*sprite.Source, sprite.Region)) {
            EM_CORE_WARN(
                "Component registry: '{}' is a crop of '{}' that is not a named frame; omitted",
                field.Name, found->Path);
            return false;
        }
        Json asset = Json::object();
        asset["path"] = found->Path;
        object[key] = std::move(asset);
        return true;
    }
    case FieldKind::Texture: {
        const Texture* texture = ReadPod<const Texture*>(data, field.Offset);
        if (!texture || !load.Assets)
            return false;
        const std::optional<TextureLocation> found = load.Assets->FindTexture(texture);
        if (!found) {
            EM_CORE_WARN("Component registry: texture for '{}' is not a loaded asset; omitted",
                         field.Name);
            return false;
        }
        const std::string& path =
            found->Atlas && !found->Image.empty() ? found->Image : found->Path;
        if (path.empty()) {
            EM_CORE_WARN("Component registry: texture for '{}' has no path; omitted", field.Name);
            return false;
        }
        Json asset = Json::object();
        asset["path"] = path;
        object[key] = std::move(asset);
        return true;
    }
    }
    return false;
}

void ReadField(void* data, const FieldDesc& field, const Json& value, const Io& io)
{
    switch (field.Kind) {
    case FieldKind::Int:
        if (const std::optional<i32> number = ReadI32(value))
            WritePod(data, field.Offset, *number);
        else
            EM_CORE_WARN("{} {}: '{}' must be a whole number; ignored", io.Label, io.Source,
                         field.Name);
        return;
    case FieldKind::UInt:
        if (const std::optional<u32> number = ReadU32(value))
            WritePod(data, field.Offset, *number);
        else
            EM_CORE_WARN("{} {}: '{}' must be a whole number >= 0; ignored", io.Label, io.Source,
                         field.Name);
        return;
    case FieldKind::Float:
        if (value.is_number())
            WritePod(data, field.Offset, value.get<f32>());
        else
            EM_CORE_WARN("{} {}: '{}' must be a number; ignored", io.Label, io.Source, field.Name);
        return;
    case FieldKind::Bool:
        if (value.is_boolean())
            WritePod(data, field.Offset, value.get<bool>());
        else
            EM_CORE_WARN("{} {}: '{}' must be true or false; ignored", io.Label, io.Source,
                         field.Name);
        return;
    case FieldKind::Vec2: {
        Vec2 current = ReadPod<Vec2>(data, field.Offset);
        f32 pair[2] = {current.x, current.y};
        if (!ReadFloats(value, pair, 2, false)) {
            EM_CORE_WARN("{} {}: '{}' must be [x, y]; ignored", io.Label, io.Source, field.Name);
            return;
        }
        WritePod(data, field.Offset, Vec2{pair[0], pair[1]});
        return;
    }
    case FieldKind::Vec3: {
        Vec3 current = ReadPod<Vec3>(data, field.Offset);
        f32 xyz[3] = {current.x, current.y, current.z};
        if (!ReadFloats(value, xyz, 3, false)) {
            EM_CORE_WARN("{} {}: '{}' must be [x, y, z]; ignored", io.Label, io.Source, field.Name);
            return;
        }
        WritePod(data, field.Offset, Vec3{xyz[0], xyz[1], xyz[2]});
        return;
    }
    case FieldKind::Vec4: {
        Vec4 current = ReadPod<Vec4>(data, field.Offset);
        f32 rgba[4] = {current.x, current.y, current.z, current.w};
        if (!ReadFloats(value, rgba, 4, true)) {
            EM_CORE_WARN("{} {}: '{}' must be [x, y, z] or [x, y, z, w]; ignored", io.Label,
                         io.Source, field.Name);
            return;
        }
        WritePod(data, field.Offset, Vec4{rgba[0], rgba[1], rgba[2], rgba[3]});
        return;
    }
    case FieldKind::String:
        if (value.is_string())
            *StringAt(data, field.Offset) = value.get<std::string>();
        else
            EM_CORE_WARN("{} {}: '{}' must be a string; ignored", io.Label, io.Source, field.Name);
        return;
    case FieldKind::Enum: {
        if (!value.is_string()) {
            EM_CORE_WARN("{} {}: '{}' must be an enum name; ignored", io.Label, io.Source,
                         field.Name);
            return;
        }
        const std::string name = value.get<std::string>();
        for (usize i = 0; i < field.Values.size(); ++i) {
            if (field.Values[i] == name) {
                WriteEnum(static_cast<u8*>(data) + field.Offset, field, static_cast<i64>(i));
                return;
            }
        }
        EM_CORE_WARN("{} {}: '{}' has no value '{}'; ignored", io.Label, io.Source, field.Name,
                     name);
        return;
    }
    case FieldKind::Entity:
        return; // world: remapped after every entity exists; prefab: cleared by the caller
    case FieldKind::Sprite:
    case FieldKind::Texture: {
        std::string path;
        std::string frame;
        if (!ReadAssetJson(value, path, frame, io, field.Name))
            return;
        // No asset manager: leave the pointer defaulted. The other fields of this component
        // still load.
        if (!io.Load.Assets)
            return;
        if (field.Kind == FieldKind::Sprite)
            ApplySprite(*reinterpret_cast<Sprite*>(static_cast<u8*>(data) + field.Offset), path,
                        frame, *io.Load.Assets);
        else
            ApplyTexture(*reinterpret_cast<const Texture**>(static_cast<u8*>(data) + field.Offset),
                         path, frame, *io.Load.Assets);
        return;
    }
    }
}

void ClearPrefabEntities(void* data, const ComponentDesc& desc, const Json& object, const Io& io)
{
    for (const FieldDesc& field : desc.Fields) {
        if (field.Kind != FieldKind::Entity)
            continue;
        const auto it = object.find(field.Name);
        if (it == object.end() || it->is_null())
            continue;
        if (const std::optional<u32> id = ReadU32(*it)) {
            if (*id != 0)
                EM_CORE_WARN("{} {}: entity field '{}' id {} was cleared; a prefab cannot point "
                             "at another entity",
                             io.Label, io.Source, field.Name, *id);
        } else {
            EM_CORE_WARN("{} {}: entity field '{}' must be a whole number; cleared", io.Label,
                         io.Source, field.Name);
        }
        WritePod(data, field.Offset, Entity{});
    }
}

void ReadObject(Entity entity, const Json& object, const Io& io)
{
    for (auto it = object.begin(); it != object.end(); ++it) {
        if (Structural(it.key()))
            continue;
        const ComponentDesc* desc = io.Registry.Find(it.key());
        if (!desc) {
            EM_CORE_WARN("{} {}: unknown component '{}'; skipped", io.Label, io.Source, it.key());
            continue;
        }
        if (!it->is_object()) {
            EM_CORE_WARN("{} {}: component '{}' must be an object; skipped", io.Label, io.Source,
                         desc->Name);
            continue;
        }
        if (desc->Add)
            desc->Add(entity);
        void* data = desc->Get ? desc->Get(entity) : nullptr;
        if (desc->Read) {
            if (data)
                desc->Read(data, ComponentJson::Reader(&*it, io.Source, desc->Name), io.Load);
            continue;
        }
        if (desc->Tag || !data)
            continue;
        for (const FieldDesc& field : desc->Fields) {
            if (field.Kind == FieldKind::Entity)
                continue;
            const auto fieldIt = it->find(field.Name);
            if (fieldIt == it->end())
                continue;
            ReadField(data, field, *fieldIt, io);
        }
        if (io.Prefab)
            ClearPrefabEntities(data, *desc, *it, io);
    }
}

void RemapEntities(Entity entity, const Json& object, const Io& io,
                   const std::map<u32, Entity>& ids)
{
    for (const ComponentDesc& desc : io.Registry.GetComponents()) {
        if (desc.Read || desc.Tag || !desc.Has || !desc.Has(entity) || !desc.Get)
            continue;
        const auto component = object.find(desc.Name);
        if (component == object.end() || !component->is_object())
            continue;
        void* data = desc.Get(entity);
        if (!data)
            continue;
        for (const FieldDesc& field : desc.Fields) {
            if (field.Kind != FieldKind::Entity)
                continue;
            const auto it = component->find(field.Name);
            if (it == component->end() || it->is_null())
                continue;
            const std::optional<u32> id = ReadU32(*it);
            if (!id) {
                EM_CORE_WARN("{} {}: entity field '{}' must be a whole number; ignored", io.Label,
                             io.Source, field.Name);
                continue;
            }
            const auto found = ids.find(*id);
            if (found != ids.end())
                WritePod(data, field.Offset, found->second);
        }
    }
}

void WriteComponents(Json& node, Entity entity, const ComponentRegistry& registry,
                     const LoadContext& load, bool prefab)
{
    for (const ComponentDesc& desc : registry.GetComponents()) {
        if (!desc.Has || !desc.Has(entity))
            continue;
        if (prefab && desc.Transient)
            continue;
        void* data = desc.Get ? desc.Get(entity) : nullptr;
        if (desc.Write) {
            if (!data)
                continue;
            Json object = Json::object();
            FieldWriter writer = ComponentJson::Writer(&object);
            desc.Write(data, writer, load);
            node[desc.Name] = std::move(object);
            continue;
        }
        if (desc.Tag) {
            node[desc.Name] = Json::object();
            continue;
        }
        if (!data)
            continue;
        Json object = Json::object();
        bool wrote = false;
        for (const FieldDesc& field : desc.Fields) {
            if (prefab && field.Transient)
                continue;
            wrote = WriteField(object, field, data, load) || wrote;
        }
        if (wrote)
            node[desc.Name] = std::move(object);
    }
}

Json EntityNode(Entity entity, const ComponentRegistry& registry, const LoadContext& load)
{
    Json node = Json::object();
    node["id"] = entity.ToU32();
    WriteComponents(node, entity, registry, load, false);
    return node;
}

// Animator has private state and an Animation* that must outlive it. Callbacks are not saved.
// Play starts the clip from the first frame; the exact frame time is a later change.
void WriteAnimator(const void* component, FieldWriter& writer, const LoadContext& load)
{
    const Animator& animator = *static_cast<const Animator*>(component);
    writer.Float("speed", animator.GetSpeed());
    writer.Bool("playing", animator.IsPlaying());
    writer.Bool("finished", animator.IsFinished());
    const Animation* animation = animator.GetAnimation();
    if (!animation)
        return;
    if (load.Assets) {
        if (const std::optional<AnimationLocation> found = load.Assets->FindAnimation(animation)) {
            writer.String("animation", found->Name);
            writer.String("atlas", found->Path);
            return;
        }
        if (!animation->Name.empty())
            EM_CORE_WARN("Component registry: animation '{}' is not from a loaded atlas; the "
                         "atlas path was omitted",
                         animation->Name);
    }
    writer.String("animation", animation->Name);
}

void ReadAnimator(void* component, const FieldReader& reader, const LoadContext& load)
{
    Animator& animator = *static_cast<Animator*>(component);
    f32 speed = animator.GetSpeed();
    if (reader.TryFloat("speed", speed))
        animator.SetSpeed(speed);
    std::string name;
    std::string path;
    const bool hasName = reader.TryString("animation", name);
    const bool hasPath = reader.TryString("atlas", path);
    if (load.Assets && hasName && hasPath && !name.empty() && !path.empty()) {
        const AssetHandle<TextureAtlas> atlas = load.Assets->Load<TextureAtlas>(path);
        animator.Play(atlas->GetAnimation(name));
    }
    bool playing = true;
    if (reader.TryBool("playing", playing) && !playing)
        animator.Stop();
    // Written so a snapshot can show it. v1 does not restore the flag: Play starts the clip.
    bool finished = false;
    if (reader.TryBool("finished", finished))
        (void)finished;
}

} // namespace

// --- Registration ---

void ComponentRegistry::Warn(std::string_view message)
{
    EM_CORE_WARN("Component registry: {}", message);
}

bool ComponentRegistry::ReservedName(std::string_view name)
{
    return Structural(name);
}

const ComponentDesc* ComponentRegistry::Find(std::string_view name) const
{
    for (const ComponentDesc& desc : m_Components)
        if (desc.Name == name)
            return &desc;
    return nullptr;
}

void ComponentRegistry::PushField(usize index, FieldDesc field)
{
    if (index >= m_Components.size())
        return;
    if (field.Name.empty()) {
        Warn("a field name is empty; ignored");
        return;
    }
    ComponentDesc& desc = m_Components[index];
    for (const FieldDesc& existing : desc.Fields) {
        if (existing.Name == field.Name) {
            Warn("field '" + field.Name + "' is already on '" + desc.Name + "'; ignored");
            return;
        }
    }
    if (desc.Transient)
        field.Transient = true;
    desc.Fields.push_back(std::move(field));
}

void ComponentRegistry::HintColor(usize index)
{
    if (index >= m_Components.size())
        return;
    ComponentDesc& desc = m_Components[index];
    if (desc.Fields.empty()) {
        Warn("AsColor() with no field on '" + desc.Name + "'; ignored");
        return;
    }
    FieldDesc& field = desc.Fields.back();
    if (field.Kind != FieldKind::Vec4) {
        Warn("AsColor() on '" + desc.Name + "." + field.Name + "' which is not a Vec4; ignored");
        return;
    }
    field.Color = true;
}

void ComponentRegistry::HintAngle(usize index)
{
    if (index >= m_Components.size())
        return;
    ComponentDesc& desc = m_Components[index];
    if (desc.Fields.empty()) {
        Warn("AsAngle() with no field on '" + desc.Name + "'; ignored");
        return;
    }
    FieldDesc& field = desc.Fields.back();
    if (field.Kind != FieldKind::Float) {
        Warn("AsAngle() on '" + desc.Name + "." + field.Name + "' which is not an f32; ignored");
        return;
    }
    field.Angle = true;
}

void ComponentRegistry::HintValues(usize index, std::vector<std::string> values)
{
    if (index >= m_Components.size())
        return;
    ComponentDesc& desc = m_Components[index];
    if (desc.Fields.empty()) {
        Warn("Values() with no field on '" + desc.Name + "'; ignored");
        return;
    }
    FieldDesc& field = desc.Fields.back();
    if (field.Kind != FieldKind::Enum) {
        Warn("Values() on '" + desc.Name + "." + field.Name + "' which is not an enum; ignored");
        return;
    }
    field.Values = std::move(values);
}

void ComponentRegistry::HintTransient(usize index)
{
    if (index >= m_Components.size())
        return;
    ComponentDesc& desc = m_Components[index];
    // No fields yet: the component itself (every field added after this is transient too).
    if (desc.Fields.empty())
        desc.Transient = true;
    else
        desc.Fields.back().Transient = true;
}

void ComponentRegistry::HintCustom(usize index, ComponentWriteFn write, ComponentReadFn read)
{
    if (index >= m_Components.size())
        return;
    if (!write && !read) {
        Warn("Custom() needs a read or a write function; ignored");
        return;
    }
    ComponentDesc& desc = m_Components[index];
    desc.Write = write;
    desc.Read = read;
}

ComponentRegistry& GetComponentRegistry()
{
    static ComponentRegistry registry;
    return registry;
}

void RegisterEngineComponents(ComponentRegistry& registry)
{
    // World::Doomed is the private tag Destroy puts on an entity until Flush. It is not a
    // component games save, and it is not registered.
    if (!registry.Contains<Transform>()) {
        registry.Add<Transform>("Transform")
            .Field("position", &Transform::Position)
            .Field("rotation", &Transform::Rotation)
            .AsAngle()
            .Field("scale", &Transform::Scale);
    }
    if (!registry.Contains<Velocity>()) {
        registry.Add<Velocity>("Velocity")
            .Field("linear", &Velocity::Linear)
            .Field("angular", &Velocity::Angular);
    }
    if (!registry.Contains<PreviousTransform>()) {
        registry.Add<PreviousTransform>("PreviousTransform")
            .Transient()
            .Field("position", &PreviousTransform::Value, &Transform::Position)
            .Field("rotation", &PreviousTransform::Value, &Transform::Rotation)
            .AsAngle()
            .Field("scale", &PreviousTransform::Value, &Transform::Scale)
            .Field("valid", &PreviousTransform::Valid);
    }
    if (!registry.Contains<SpriteRenderer>()) {
        registry.Add<SpriteRenderer>("SpriteRenderer")
            .Asset("image", &SpriteRenderer::Image)
            .Field("size", &SpriteRenderer::Options, &SpriteOptions::Size)
            .Field("scale", &SpriteRenderer::Options, &SpriteOptions::Scale)
            .Field("rotation", &SpriteRenderer::Options, &SpriteOptions::Rotation)
            .AsAngle()
            .Field("origin", &SpriteRenderer::Options, &SpriteOptions::Origin)
            .Field("tint", &SpriteRenderer::Options, &SpriteOptions::Tint)
            .AsColor()
            .Field("flipX", &SpriteRenderer::Options, &SpriteOptions::FlipX)
            .Field("flipY", &SpriteRenderer::Options, &SpriteOptions::FlipY)
            .Field("pixelSnap", &SpriteRenderer::Options, &SpriteOptions::PixelSnap)
            .Asset("normalMap", &SpriteRenderer::Options, &SpriteOptions::NormalMap)
            .Field("layer", &SpriteRenderer::Layer);
    }
    if (!registry.Contains<Collider>()) {
        registry.Add<Collider>("Collider")
            .Field("shape", &Collider::Shape)
            .Values({"Circle", "Box"})
            .Field("radius", &Collider::Radius)
            .Field("halfSize", &Collider::HalfSize)
            .Field("offset", &Collider::Offset)
            .Field("layer", &Collider::Layer)
            .Field("mask", &Collider::Mask);
    }
    if (!registry.Contains<Animator>())
        registry.Add<Animator>("Animator").Custom(&WriteAnimator, &ReadAnimator);
}

// --- Documents ---

std::string WorldToJson(const World& world, const ComponentRegistry& registry,
                        const LoadContext& load)
{
    Json root = Json::object();
    root["format"] = kWorldFormat;
    root["version"] = kVersion;
    Json entities = Json::array();
    for (const Entity entity : LivingEntities(world))
        entities.push_back(EntityNode(entity, registry, load));
    root["entities"] = std::move(entities);
    return root.dump(2) + '\n';
}

std::string EntityToJson(Entity entity, const ComponentRegistry& registry, const LoadContext& load)
{
    Json root = Json::object();
    root["format"] = kWorldFormat;
    root["version"] = kVersion;
    Json entities = Json::array();
    if (entity.IsValid())
        entities.push_back(EntityNode(entity, registry, load));
    root["entities"] = std::move(entities);
    return root.dump(2) + '\n';
}

std::string PrefabToJson(Entity entity, const ComponentRegistry& registry, const LoadContext& load)
{
    Json root = Json::object();
    root["format"] = kPrefabFormat;
    root["version"] = kVersion;
    if (entity.IsValid())
        WriteComponents(root, entity, registry, load, true);
    return root.dump(2) + '\n';
}

std::unique_ptr<World> ParseWorld(std::string_view json, ComponentRegistry& registry,
                                  const LoadContext& load, std::string_view source)
{
    try {
        const Json root = Json::parse(json, nullptr, false);
        if (!HeaderOk(root, kWorldFormat, source, "World"))
            return nullptr;
        if (!root.contains("entities") || !root["entities"].is_array()) {
            EM_CORE_ERROR("World {}: \"entities\" must be an array", source);
            return nullptr;
        }
        auto world = std::make_unique<World>();
        const Io io{.Registry = registry, .Load = load, .Source = source, .Label = "World"};
        std::vector<Entity> spawned;
        std::map<u32, Entity> ids;
        spawned.reserve(root["entities"].size());
        for (const Json& node : root["entities"]) {
            if (!node.is_object()) {
                EM_CORE_WARN("World {}: an entry in \"entities\" is not an object; skipped",
                             source);
                spawned.push_back({});
                continue;
            }
            const Entity entity = world->Spawn();
            spawned.push_back(entity);
            if (node.contains("id")) {
                if (const std::optional<u32> id = ReadU32(node["id"])) {
                    if (ids.contains(*id))
                        EM_CORE_WARN("World {}: duplicate entity id {}; the first one is kept",
                                     source, *id);
                    else
                        ids.emplace(*id, entity);
                } else {
                    EM_CORE_WARN("World {}: entity \"id\" must be a whole number >= 0", source);
                }
            }
            ReadObject(entity, node, io);
        }
        for (usize i = 0; i < spawned.size(); ++i) {
            if (!spawned[i])
                continue;
            RemapEntities(spawned[i], root["entities"][i], io, ids);
        }
        return world;
    } catch (const std::exception& error) {
        EM_CORE_ERROR("World {}: {}", source, error.what());
        return nullptr;
    }
}

Entity SpawnPrefab(World& world, std::string_view json, ComponentRegistry& registry,
                   const LoadContext& load, std::string_view source)
{
    Entity spawned;
    try {
        const Json root = Json::parse(json, nullptr, false);
        if (!HeaderOk(root, kPrefabFormat, source, "Prefab"))
            return {};
        const Io io{.Registry = registry,
                    .Load = load,
                    .Source = source,
                    .Label = "Prefab",
                    .Prefab = true};
        spawned = world.Spawn();
        ReadObject(spawned, root, io);
        return spawned;
    } catch (const std::exception& error) {
        EM_CORE_ERROR("Prefab {}: {}", source, error.what());
        if (spawned)
            spawned.Destroy(); // deferred: gone at the caller's next Flush, not here
        return {};
    }
}

} // namespace Emerald
