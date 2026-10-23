// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// mcp_server.h — MCP JSON-RPC 2.0 сервер для BioNeuronStudio.
// Встраивается в процесс Студии, слушает stdin/stdout.
// Включается флагом --mcp. Собирается опционально (STUDIO_MCP_SERVER=ON).
#pragma once

#ifdef STUDIO_MCP_SERVER

#include "mcp_json.h"
#include <thread>
#include <mutex>
#include <atomic>
#include <string>
#include <functional>
#include <vector>

class NetworkModel;
class SimulationBridge;

struct McpTool {
    const char* name;
    const char* description;
    const char* input_schema;  // JSON string
};

class McpServer {
public:
    // Коллбэки — устанавливаются при инициализации (Application::Init)
    // Возвращают mcp::Json (результат) или null (ошибка)
    using ScreenshotFn = std::function<std::vector<uint8_t>(int w, int h)>;
    using GetStateFn   = std::function<mcp::Json(const std::string& what)>;
    using ClickFn      = std::function<bool(double x, double y, const char* button)>;
    using KeyFn        = std::function<bool(const char* key, const char* mods)>;
    using MenuFn       = std::function<bool(const char* path_json)>;

    ScreenshotFn on_screenshot;
    GetStateFn   on_get_state;
    ClickFn      on_click;
    KeyFn        on_key;
    MenuFn       on_menu;

    McpServer();
    ~McpServer();

    // Запуск фонового потока (после установки коллбэков)
    void start();
    void stop();

    bool running() const { return running_.load(); }

    // Зарегистрированные инструменты (для tools/list)
    static const std::vector<McpTool>& tools();

private:
    void loop();                        // главный цикл: читает stdin → обрабатывает → пишет stdout
    mcp::Json handle_request(const mcp::Json& req);  // диспетчеризация методов
    mcp::Json handle_tools_list();
    mcp::Json handle_tools_call(const mcp::Json& params);
    void send_response(const mcp::Json& resp);        // пишет JSON в stdout + \n

    std::thread thread_;
    std::mutex  write_mutex_;           // защита stdout
    std::atomic<bool> running_{false};

    // base64-кодирование (для изображений)
    static std::string base64_encode(const uint8_t* data, size_t len);
};

#endif // STUDIO_MCP_SERVER
