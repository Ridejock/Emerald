#include "LoadUtil.h"

#include <limits>

namespace NationUnborn {

const JsonValue* JsonReader::RequireObject(const JsonValue& value, const std::string& path)
{
    if (!value.IsObject()) {
        Fail(path, "type", "expected object");
        return nullptr;
    }
    return &value;
}

const JsonValue* JsonReader::RequireField(const JsonValue& object, const char* key,
                                          const std::string& path)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return nullptr;
    }
    return field_;
}

bool JsonReader::RejectUnknown(const JsonValue& object, const char* const* allowed,
                               int allowedCount, const std::string& path)
{
    bool ok_ = true;
    for (const auto& entry_ : object.m_Object) {
        bool known_ = false;
        for (int i_ = 0; i_ < allowedCount; ++i_) {
            if (entry_.first == allowed[i_]) {
                known_ = true;
                break;
            }
        }
        if (!known_) {
            Fail(path + "." + entry_.first, "unknown_field",
                 "unknown field '" + entry_.first + "'");
            ok_ = false;
        }
    }
    return ok_;
}

bool JsonReader::ReadI32(const JsonValue& object, const char* key, const std::string& path,
                         i32& out, bool required)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        if (required)
            Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return !required;
    }
    if (!field_->IsNumber() || !field_->m_IsInteger) {
        Fail(path + "." + key, "type", std::string("'") + key + "' must be an integer");
        return false;
    }
    if (field_->m_Integer < std::numeric_limits<i32>::min() ||
        field_->m_Integer > std::numeric_limits<i32>::max()) {
        Fail(path + "." + key, "range", std::string("'") + key + "' is out of 32-bit range");
        return false;
    }
    out = static_cast<i32>(field_->m_Integer);
    return true;
}

bool JsonReader::ReadU64(const JsonValue& object, const char* key, const std::string& path,
                         u64& out, bool required)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        if (required)
            Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return !required;
    }
    if (!field_->IsNumber() || !field_->m_IsInteger || field_->m_Integer < 0) {
        Fail(path + "." + key, "type", std::string("'") + key + "' must be a nonnegative integer");
        return false;
    }
    out = static_cast<u64>(field_->m_Integer);
    return true;
}

bool JsonReader::ReadBool(const JsonValue& object, const char* key, const std::string& path,
                          bool& out, bool required)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        if (required)
            Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return !required;
    }
    if (!field_->IsBool()) {
        Fail(path + "." + key, "type", std::string("'") + key + "' must be true or false");
        return false;
    }
    out = field_->m_Bool;
    return true;
}

bool JsonReader::ReadString(const JsonValue& object, const char* key, const std::string& path,
                            std::string& out, bool required)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        if (required)
            Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return !required;
    }
    if (!field_->IsString()) {
        Fail(path + "." + key, "type", std::string("'") + key + "' must be a string");
        return false;
    }
    out = field_->m_String;
    return true;
}

bool JsonReader::ReadHex(const JsonValue& object, const char* key, const std::string& path,
                         Hex& out, bool required)
{
    const JsonValue* field_ = object.Find(key);
    if (field_ == nullptr) {
        if (required)
            Fail(path + "." + key, "missing_field", std::string("missing '") + key + "'");
        return !required;
    }
    if (!field_->IsObject()) {
        Fail(path + "." + key, "type", std::string("'") + key + "' must be a hex object");
        return false;
    }
    const char* allowed_[] = {"q", "r"};
    RejectUnknown(*field_, allowed_, 2, path + "." + key);
    i32 q_ = 0;
    i32 r_ = 0;
    const bool qOk_ = ReadI32(*field_, "q", path + "." + key, q_, true);
    const bool rOk_ = ReadI32(*field_, "r", path + "." + key, r_, true);
    if (!qOk_ || !rOk_)
        return false;
    out = Hex{q_, r_};
    return true;
}

} // namespace NationUnborn
