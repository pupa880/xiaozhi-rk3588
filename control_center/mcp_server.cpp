#include "mcp_server.h"

static std::vector<McpTool*> g_tools;

int send_mcp_message(const json& payload) {
    // 创建一个 nlohmann::json 对象来构建消息
    nlohmann::json message_json;

    // 添加字段
    message_json["session_id"] = Setting::getInstance().session_id;
    message_json["type"] = "mcp";
    // payload 本身已经是 JSON 字符串，直接解析并赋值
    message_json["payload"] = payload;

    // 序列化为字符串
    std::string message = message_json.dump();

    // 发送消息
    return websocket_send_text(message.c_str(), message.size());
}

void reply_result(int id, const json& result) {
    // 使用 nlohmann::json 构造完整的 JSON-RPC 响应对象
    json response = {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"result", result} // 直接使用传入的 json 对象
    };

    // 发送消息
    int ret = send_mcp_message(response);
    if(ret != 0) {
        printf("send mcp message failed, ret: %d\n", ret);
    }
}

void reply_error(int id, const std::string& message) {
    // 使用 nlohmann::json 构造完整的 JSON-RPC 错误响应对象
    // nlohmann::json 会自动处理字符串转义，例如消息中的引号
    json response = {
        {"jsonrpc", "2.0"},
        {"id", id},
        {"error", {
            {"message", message} // 字符串会自动被加上引号并转义
        }}
    };

    // 发送消息
    int ret = send_mcp_message(response);
    if (ret != 0) {
        printf("send mcp message failed, ret: %d\n", ret);
    }
}

void mcp_add_tool(McpTool* tool) {
    // Prevent adding duplicate tools
    if (std::find_if(g_tools.begin(), g_tools.end(), [tool](const McpTool* t) { return t->name() == tool->name(); }) != g_tools.end()) {
        printf("Tool %s already added\n", tool->name().c_str());
        return;
    }

    printf("Add tool: %s%s\n", tool->name().c_str(), tool->user_only() ? " [user]" : "");
    g_tools.push_back(tool);
}

void mcp_add_tool(const std::string& name, const std::string& description, const PropertyList& properties, std::function<ReturnValue(const PropertyList&)> callback) {
    mcp_add_tool(new McpTool(name, description, properties, callback));
}

void get_tools_list(int id, const std::string& cursor, bool list_user_only_tools) {
    const std::size_t max_payload_size = 8000; // 使用 std::size_t 更符合表示大小
    json response_json; // 使用 nlohmann::json 构建响应
    response_json["tools"] = json::array(); // 初始化 "tools" 为一个空数组

    bool found_cursor = cursor.empty();
    auto it = g_tools.begin();
    std::string next_cursor = "";

    while (it != g_tools.end()) {
        // 如果我们还没有找到起始位置，继续搜索
        if (!found_cursor) {
            if ((*it)->name() == cursor) {
                found_cursor = true;
            } else {
                ++it;
                continue;
            }
        }

        if (!list_user_only_tools && (*it)->user_only()) {
            ++it;
            continue;
        }

        // 获取当前工具的 JSON 表示
        json tool_json = (*it)->to_json();

        if (response_json.dump().length() +  tool_json.dump().length() + 30> max_payload_size) {
            // 如果超出限制，移除刚刚添加的工具
            response_json["tools"].erase(response_json["tools"].end() - 1);
            // 设置 next_cursor 为当前工具（即下一个起始点）
            next_cursor = (*it)->name();
            break; // 退出循环
        }

        response_json["tools"].push_back(tool_json);
        ++it;
    }

    // --- 检查是否成功添加了至少一个工具 ---
    // 如果 tools 数组为空，并且工具列表不为空，说明第一个工具就超限了
    if (response_json["tools"].empty() && !g_tools.empty()) {
        if (!next_cursor.empty()) {
             printf("tools/list: Failed to add tool %s because of payload size limit\n", next_cursor.c_str());
             reply_error(id, "Failed to add tool " + next_cursor + " because of payload size limit");
        } else {
             printf("tools/list: Failed to add any tool, likely due to size limit starting with %s\n", next_cursor.c_str());
             reply_error(id, "Failed to add any tool, likely due to size limit starting with " + next_cursor);
        }
        return;
    }

    // --- 构建最终的 JSON 响应 ---
    if (!next_cursor.empty()) {
        response_json["nextCursor"] = next_cursor;
    }

    // 序列化为字符串并发送
    reply_result(id, response_json);
}

void do_tool_call(int id, const std::string& tool_name, const json* tool_arguments_json) {
    // --- 1. 查找工具 ---
    auto tool_iter = std::find_if(g_tools.begin(), g_tools.end(), 
                                 [&tool_name](const McpTool* tool) { 
                                     return tool->name() == tool_name; 
                                 });
    
    if (tool_iter == g_tools.end()) {
        printf("tools/call: Unknown tool: %s\n", tool_name.c_str());
        reply_error(id, "Unknown tool: " + tool_name);
        return;
    }

    // --- 2. 准备参数列表 ---
    PropertyList arguments = (*tool_iter)->properties();

    try {
        // --- 3. 解析并填充参数 ---
        // 遍历工具期望的参数列表
        for (auto& argument : arguments) {
            bool found = false;
            
            // 检查传入的参数对象是否为 JSON 对象
            if (tool_arguments_json && tool_arguments_json->is_object()) {
                // 尝试在传入的参数中查找当前需要的参数
                auto it = tool_arguments_json->find(argument.name());
                
                // 如果找到了这个参数
                if (it != tool_arguments_json->end()) {
                    const auto& value = *it; // 获取该参数的 JSON 值

                    // 根据期望的类型进行检查和转换
                    if (argument.type() == kPropertyTypeBoolean && value.is_boolean()) {
                        argument.set_value<bool>(value.get<bool>());
                        found = true;
                    } else if (argument.type() == kPropertyTypeInteger && value.is_number_integer()) {
                        argument.set_value<int>(value.get<int>());
                        found = true;
                    } else if (argument.type() == kPropertyTypeString && value.is_string()) {
                        argument.set_value<std::string>(value.get<std::string>());
                        found = true;
                    }
                    // 可以根据需要添加更多类型检查，例如浮点数
                    // else if (argument.type() == kPropertyTypeNumber && value.is_number()) {
                    //     argument.set_value<double>(value.get<double>());
                    //     found = true;
                    // }
                }
            }

            // 如果没有找到该参数，且该参数没有默认值，则报错
            if (!argument.has_default_value() && !found) {
                printf("tools/call: Missing valid argument: %s\n", argument.name().c_str());
                reply_error(id, "Missing valid argument: " + argument.name());
                return; // 直接返回，不执行工具
            }
            // 如果没有找到但有默认值，则跳过，PropertyList 应该已经包含了默认值
        }
    } catch (const std::exception& e) {
        printf("tools/call: Error processing arguments: %s\n", e.what());
        reply_error(id, std::string("Error processing arguments: ") + e.what());
        return; // 发生异常，不执行工具
    }

    // --- 4. 创建线程并执行工具调用 ---
    std::thread t([id, tool_iter, tool_name, arguments = std::move(arguments)]() {
        try {
            // 调用工具的 Call 方法，并获取返回的 nlohmann::json 对象
            json result_json = (*tool_iter)->Call(arguments);
            
            // 发送成功响应
            reply_result(id, result_json);
        } catch (const std::exception& e) {
            // 捕获工具执行过程中可能抛出的异常
            printf("tools/call: Exception during tool execution: %s\n", e.what());
            reply_error(id, std::string("Exception during tool execution: ") + e.what());
        }
    });

    t.detach();
}

void parse_mcp_json(json j) {
    if(j.is_null()) {
        std::cout << "mcp json is null" << std::endl;
        return;
    }

        // Check JSONRPC version
    if (!j.contains("jsonrpc") || !j["jsonrpc"].is_string() || j["jsonrpc"] != "2.0") {
        printf("Invalid JSONRPC version: %s\n", j.contains("jsonrpc") ? j["jsonrpc"].dump().c_str() : "null");
        return;
    }

    // Check method
    if (!j.contains("method") || !j["method"].is_string()) {
        printf("Missing method\n");
        return;
    }

    std::string method_str = j["method"];
    if (method_str.find("notifications") == 0) {
        return;
    }

    // Check params
    if (j.contains("params") && !j["params"].is_object()) {
        printf("Invalid params for method: %s\n", method_str.c_str());
        return;
    }

    // Check id
    if (!j.contains("id") || !j["id"].is_number_integer()) {
        printf("Invalid id for method: %s\n", method_str.c_str());
        return;
    }

    int id_int = j["id"];

    if (method_str == "initialize") {
        // TODO: 这里是视觉服务的初始化，需要后面实现
        // if (j.contains("params") && j["params"].is_object()) {
        //     if (j["params"].contains("capabilities")) {
        //         ParseCapabilities(j["params"]["capabilities"]);
        //     }
        // }
        
        #define BOARD_NAME "xiaozhi-rk3588"
        json result = {
            {"protocolVersion", "2024-11-05"},
            {"capabilities", {
                {"tools", json::object()} // empty object
            }},
            {"serverInfo", {// TODO: 这里的向服务器返回的设备信息为硬编码，需要修改
                {"name", BOARD_NAME},
                {"version", "0.0.1"}
            }}
        };
        reply_result(id_int, result);

    } else if (method_str == "tools/list") {
        std::string cursor_str = "";
        bool list_user_only_tools = false;

        if (j.contains("params") && j["params"].is_object()) {
            if (j["params"].contains("cursor") && j["params"]["cursor"].is_string()) {
                cursor_str = j["params"]["cursor"];
            }
            if (j["params"].contains("withUserTools") && j["params"]["withUserTools"].is_boolean()) {
                list_user_only_tools = j["params"]["withUserTools"];
            }
        }

        get_tools_list(id_int, cursor_str, list_user_only_tools);

    } else if (method_str == "tools/call") {
        if (!j.contains("params") || !j["params"].is_object()) {
            printf("tools/call: Missing params\n");
            reply_error(id_int, "Missing params");
            return;
        }

        const auto& params = j["params"];

        if (!params.contains("name") || !params["name"].is_string()) {
            printf("tools/call: Missing name\n");
            reply_error(id_int, "Missing name");
            return;
        }

        if (params.contains("arguments") && !params["arguments"].is_object()) {
            printf("tools/call: Invalid arguments\n");
            reply_error(id_int, "Invalid arguments");
            return;
        }

        std::string tool_name = params["name"];
        const json& tool_arguments = params.value("arguments", json::object()); // default to empty object

        do_tool_call(id_int, tool_name, &tool_arguments);
    } else {
        printf("Method not implemented: %s\n", method_str.c_str());
        reply_error(id_int, "Method not implemented: " + method_str);
    }
}
