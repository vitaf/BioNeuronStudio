// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// ipc_client.h — Unix/TCP socket client with message framing.
#include "ipc_protocol.h"
#include <string>
#include <vector>
#include <mutex>
#include <cstdint>

class IpcClient {
public:
    enum class Transport { NONE, UNIX, TCP };

    IpcClient();
    ~IpcClient();

    // Connect to Core daemon. Tries Unix first, then TCP.
    bool connect(const char* unix_path = nullptr, const char* tcp_host = nullptr, uint16_t tcp_port = 0);
    void disconnect();
    bool isConnected() const { return fd_ >= 0; }
    Transport transport() const { return transport_; }

    // Send a message (does not wait for response)
    bool sendMessage(uint32_t type, const uint8_t* payload, uint32_t len);

    // Send a request and wait for response (blocking with timeout in ms)
    // Returns true if a response was received; out_type/out_payload contain the response.
    bool sendRequest(uint32_t type, const uint8_t* payload, uint32_t len,
                     uint32_t& out_type, std::vector<uint8_t>& out_payload, int timeout_ms = 5000);

    // Receive the next message (used for state streaming). Returns true on success.
    bool recvMessage(uint32_t& out_type, std::vector<uint8_t>& out_payload, int timeout_ms = 100);

    // Session support (0 = default)
    void setSessionId(uint32_t sid) { session_id_ = sid; }
    uint32_t sessionId() const { return session_id_; }

    // File descriptor for poll/select integration
    int fd() const { return fd_; }

private:
    int fd_ = -1;
    Transport transport_ = Transport::NONE;
    uint32_t session_id_ = 0;
    mutable std::mutex send_mutex_;
    mutable std::mutex recv_mutex_;

    bool readExact(void* buf, size_t len, int timeout_ms);
    bool writeExact(const void* buf, size_t len);
};
