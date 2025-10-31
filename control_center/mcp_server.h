#ifndef __MCP_CLIENT_H__
#define __MCP_CLIENT_H__

#include <iostream>
#include <string>
#include <vector>
#include <variant>
#include <thread>
#include <fstream>

#include "json.hpp"
#include "base64.h"
#include "websocket_client.h"
#include "setting.h"

using json = nlohmann::json;

enum PropertyType {
    kPropertyTypeBoolean,
    kPropertyTypeInteger,
    kPropertyTypeString
};

class Property {
private:
    std::string name_;
    PropertyType type_;
    std::variant<bool, int, std::string> value_;
    bool has_default_value_;
    std::optional<int> min_value_;  // 新增：整数最小值
    std::optional<int> max_value_;  // 新增：整数最大值

public:
    // Required field constructor
    Property(const std::string& name, PropertyType type)
        : name_(name), type_(type), has_default_value_(false) {}

    // Optional field constructor with default value
    template<typename T>
    Property(const std::string& name, PropertyType type, const T& default_value)
        : name_(name), type_(type), has_default_value_(true) {
        value_ = default_value;
    }

    Property(const std::string& name, PropertyType type, int min_value, int max_value)
        : name_(name), type_(type), has_default_value_(false), min_value_(min_value), max_value_(max_value) {
        if (type != kPropertyTypeInteger) {
            throw std::invalid_argument("Range limits only apply to integer properties");
        }
    }

    Property(const std::string& name, PropertyType type, int default_value, int min_value, int max_value)
        : name_(name), type_(type), has_default_value_(true), min_value_(min_value), max_value_(max_value) {
        if (type != kPropertyTypeInteger) {
            throw std::invalid_argument("Range limits only apply to integer properties");
        }
        if (default_value < min_value || default_value > max_value) {
            throw std::invalid_argument("Default value must be within the specified range");
        }
        value_ = default_value;
    }

    inline const std::string& name() const { return name_; }
    inline PropertyType type() const { return type_; }
    inline bool has_default_value() const { return has_default_value_; }
    inline bool has_range() const { return min_value_.has_value() && max_value_.has_value(); }
    inline int min_value() const { return min_value_.value_or(0); }
    inline int max_value() const { return max_value_.value_or(0); }

    template<typename T>
    inline T value() const {
        return std::get<T>(value_);
    }

    template<typename T>
    inline void set_value(const T& value) {
        // 添加对设置的整数值进行范围检查
        if constexpr (std::is_same_v<T, int>) {
            if (min_value_.has_value() && value < min_value_.value()) {
                throw std::invalid_argument("Value is below minimum allowed: " + std::to_string(min_value_.value()));
            }
            if (max_value_.has_value() && value > max_value_.value()) {
                throw std::invalid_argument("Value exceeds maximum allowed: " + std::to_string(max_value_.value()));
            }
        }
        value_ = value;
    }

    json to_json() const {
        json j;

        if (type_ == PropertyType::kPropertyTypeBoolean) {
            j["type"] = "boolean";
            if (has_default_value_) {
                // nlohmann::json 会自动处理 bool 类型
                j["default"] = value<bool>();
            }
        } else if (type_ == PropertyType::kPropertyTypeInteger) {
            j["type"] = "integer";
            if (has_default_value_) {
                // nlohmann::json 会自动处理 int/double 类型
                j["default"] = value<int>();
            }
            // 使用 .value() 或 .value_or() 访问 std::optional
            if (min_value_.has_value()) {
                j["minimum"] = min_value_.value();
            }
            if (max_value_.has_value()) {
                j["maximum"] = max_value_.value();
            }
        } else if (type_ == PropertyType::kPropertyTypeString) {
            j["type"] = "string";
            if (has_default_value_) {
                // nlohmann::json 会自动处理 std::string 类型
                j["default"] = value<std::string>();
            }
        }

        // 使用 dump() 将 json 对象序列化为未格式化的字符串
        return j;
    }
};

class PropertyList {
private:
    std::vector<Property> properties_;

public:
    PropertyList() = default;
    PropertyList(const std::vector<Property>& properties) : properties_(properties) {}
    void AddProperty(const Property& property) {
        properties_.push_back(property);
    }

    const Property& operator[](const std::string& name) const {
        for (const auto& property : properties_) {
            if (property.name() == name) {
                return property;
            }
        }
        throw std::runtime_error("Property not found: " + name);
    }

    auto begin() { return properties_.begin(); }
    auto end() { return properties_.end(); }
    auto begin() const { return properties_.begin(); }
    auto end() const { return properties_.end(); }

    std::vector<std::string> GetRequired() const {
        std::vector<std::string> required;
        for (auto& property : properties_) {
            if (!property.has_default_value()) {
                required.push_back(property.name());
            }
        }
        return required;
    }

    json to_json() const {
        json j;

        for (const auto& property : properties_) {
            json prop_json = property.to_json();
        
        // 直接将子 json 对象添加到主对象中
        // property.name().c_str() 可以直接用作 key
            j[property.name()] = std::move(prop_json); // 使用 move 提高效率
        }

        return j;
    }
};

class ImageContent {
private:
    std::string encoded_data_;
    std::string mime_type_;

    static std::string Base64Encode(const std::string& data) {
        return base64_encode(reinterpret_cast<const unsigned char*>(data.data()), data.size());
    }

public:
    ImageContent(const std::string& mime_type, const std::string& data) {
        mime_type_ = mime_type;
        // base64 encode data
        encoded_data_ = Base64Encode(data);
    }

    json to_json() const {
        json j;
        
        // 直接使用赋值操作添加键值对
        j["type"] = "image";
        j["mimeType"] = mime_type_;
        j["data"] = encoded_data_;
        
        // 使用 dump() 将 json 对象序列化为未格式化的字符串
        return j;
    }
};

// 定义 ReturnValue 类型
using ReturnValue = std::variant<std::string, bool, int, json, ImageContent*>;

// --- McpTool 类定义 ---
class McpTool {
private:
    std::string name_;
    std::string description_;
    PropertyList properties_;
    std::function<ReturnValue(const PropertyList&)> callback_;
    bool user_only_ = false;

public:
    McpTool(const std::string& name, 
            const std::string& description, 
            const PropertyList& properties, 
            std::function<ReturnValue(const PropertyList&)> callback)
        : name_(name), 
        description_(description), 
        properties_(properties), 
        callback_(callback) {}

    void set_user_only(bool user_only) { user_only_ = user_only; }
    inline const std::string& name() const { return name_; }
    inline const std::string& description() const { return description_; }
    inline const PropertyList& properties() const { return properties_; }
    inline bool user_only() const { return user_only_; }

    // --- 使用 nlohmann::json 重写的 to_json 方法 ---
    json to_json() const {
        json j;
        j["name"] = name_;
        j["description"] = description_;

        std::vector<std::string> required = properties_.GetRequired();

        // 构建 inputSchema
        nlohmann::json input_schema;
        input_schema["type"] = "object";

        input_schema["properties"] = properties_.to_json();

        if (!required.empty()) {
            input_schema["required"] = required; // vector<string> 直接转换为 JSON array
        }

        j["inputSchema"] = input_schema;

        // 添加 audience 注解（如果工具仅对用户可见）
        if (user_only_) {
            j["annotations"] = json::object();
            j["annotations"]["audience"] = {"user"}; // vector<string> 直接转换为 JSON array
        }

        return j;
    }

    // --- 使用 nlohmann::json 重写的 Call 方法 ---
    json Call(const PropertyList& properties) {
        ReturnValue return_value = callback_(properties);
        
        json result;
        json content = json::array();

        if (std::holds_alternative<ImageContent*>(return_value)) {
            ImageContent* image_content = std::get<ImageContent*>(return_value);
            if (image_content) {
                json image_obj;
                image_obj["type"] = "image";
                
                // 假设 ImageContent::to_json() 返回 JSON 字符串
                image_obj["image"] = image_content->to_json();
                
                content.push_back(std::move(image_obj));
                
                // 注意：原始代码中 delete image_content;
                // 这意味着 ImageContent* 的所有权在 ReturnValue 中。
                // 在现代 C++ 中，更推荐使用智能指针 (如 std::unique_ptr)
                // 来明确管理所有权。这里为了与原始代码行为一致，我们保留 delete。
                delete image_content;
            }
        } else {
            json text_obj;
            text_obj["type"] = "text";
            std::string text_value;

            if (std::holds_alternative<std::string>(return_value)) {
                text_value = std::get<std::string>(return_value);
            } else if (std::holds_alternative<bool>(return_value)) {
                text_value = std::get<bool>(return_value) ? "true" : "false";
            } else if (std::holds_alternative<int>(return_value)) {
                text_value = std::to_string(std::get<int>(return_value));
            } else if (std::holds_alternative<json>(return_value)) {
                // 如果返回的是 json 对象，我们将其序列化为字符串
                text_value = std::get<json>(return_value).dump();
            }

            text_obj["text"] = text_value;
            content.push_back(std::move(text_obj));
        }

        result["content"] = content;
        result["isError"] = false;

        return result;
    }
};

void parse_mcp_json(json j);
void mcp_add_tool(McpTool* tool);
void mcp_add_tool(const std::string& name, const std::string& description, const PropertyList& properties, std::function<ReturnValue(const PropertyList&)> callback);


#endif