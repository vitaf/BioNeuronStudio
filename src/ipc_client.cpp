// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "ipc_client.h"
#include "ipc_protocol.h"
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <errno.h>

IpcClient::IpcClient() = default;

IpcClient::~IpcClient() {
    disconnect();
}

void IpcClient::disconnect() {
    std::lock_guard<std::mutex> lock_s(send_mutex_);
    std::lock_guard<std::mutex> lock_r(recv_mutex_);
    if (fd_ >= 0) { close(fd_); fd_ = -1; }
    transport_ = Transport::NONE;
}

bool IpcClient::connect(const char* unix_path, const char* tcp_host, uint16_t tcp_port) {
    disconnect();

    // 1. Try Unix socket
    const char* path = unix_path ? unix_path : "/tmp/biocore.sock";
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd >= 0) {
        struct sockaddr_un addr;
        memset(&addr, 0, sizeof(addr));
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

        if (::connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            fd_ = fd;
            transport_ = Transport::UNIX;
            int opt = 1;
            setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
            printf("[ipc] Connected to Core via Unix socket: %s\n", path);
            return true;
        }
        close(fd);
    }

    // 2. Try TCP
    const char* host = tcp_host ? tcp_host : "127.0.0.1";
    uint16_t port = tcp_port ? tcp_port : 9876;

    fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd >= 0) {
        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);

        if (strcmp(host, "127.0.0.1") == 0 || strcmp(host, "localhost") == 0) {
            inet_pton(AF_INET, host, &addr.sin_addr);
        } else {
            struct hostent* he = gethostbyname(host);
            if (!he) { close(fd); return false; }
            memcpy(&addr.sin_addr, he->h_addr, he->h_length);
        }

        if (::connect(fd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            fd_ = fd;
            transport_ = Transport::TCP;
            int opt = 1;
            setsockopt(fd_, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));
            printf("[ipc] Connected to Core via TCP: %s:%u\n", host, (unsigned)port);
            return true;
        }
        close(fd);
    }

    printf("[ipc] Core not available (tried Unix %s, TCP %s:%u)\n", path, host, (unsigned)port);
    return false;
}

bool IpcClient::readExact(void* buf, size_t len, int timeout_ms) {
    size_t off = 0;
    while (off < len) {
        // Poll for readability with timeout
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(fd_, &fds);
        struct timeval tv;
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        int ret = select(fd_ + 1, &fds, nullptr, nullptr, &tv);
        if (ret <= 0) return false;

        ssize_t n = read(fd_, (char*)buf + off, len - off);
        if (n <= 0) return false;
        off += (size_t)n;
    }
    return true;
}

bool IpcClient::writeExact(const void* buf, size_t len) {
    size_t off = 0;
    while (off < len) {
        ssize_t n = write(fd_, (const char*)buf + off, len - off);
        if (n <= 0) { if (errno == EAGAIN || errno == EWOULDBLOCK) continue; return false; }
        off += (size_t)n;
    }
    return true;
}

bool IpcClient::sendMessage(uint32_t type, const uint8_t* payload, uint32_t len) {
    std::lock_guard<std::mutex> lock(send_mutex_);
    if (fd_ < 0) return false;

    // Добавить session_id если не нулевой
    uint32_t wire_type = type;
    const uint8_t* wire_payload = payload;
    uint32_t wire_len = len;
    uint8_t sid_buf[4];

    if (session_id_ != 0) {
        wire_type |= biocore_proto::MSG_FLAG_SESSION;
        sid_buf[0] = session_id_ & 0xFF;
        sid_buf[1] = (session_id_ >> 8) & 0xFF;
        sid_buf[2] = (session_id_ >> 16) & 0xFF;
        sid_buf[3] = (session_id_ >> 24) & 0xFF;
        // Послать session_id как префикс payload
        uint32_t total_len = 4 + len;
        uint8_t header[8];
        header[0] = wire_type & 0xFF;
        header[1] = (wire_type >> 8) & 0xFF;
        header[2] = (wire_type >> 16) & 0xFF;
        header[3] = (wire_type >> 24) & 0xFF;
        header[4] = total_len & 0xFF;
        header[5] = (total_len >> 8) & 0xFF;
        header[6] = (total_len >> 16) & 0xFF;
        header[7] = (total_len >> 24) & 0xFF;
        if (!writeExact(header, 8)) return false;
        if (!writeExact(sid_buf, 4)) return false;
        if (len > 0 && !writeExact(payload, len)) return false;
        return true;
    }

    uint8_t header[8];
    header[0] = wire_type & 0xFF;
    header[1] = (wire_type >> 8) & 0xFF;
    header[2] = (wire_type >> 16) & 0xFF;
    header[3] = (wire_type >> 24) & 0xFF;
    header[4] = wire_len & 0xFF;
    header[5] = (wire_len >> 8) & 0xFF;
    header[6] = (wire_len >> 16) & 0xFF;
    header[7] = (wire_len >> 24) & 0xFF;

    if (!writeExact(header, 8)) return false;
    if (len > 0 && !writeExact(payload, len)) return false;
    return true;
}

bool IpcClient::sendRequest(uint32_t type, const uint8_t* payload, uint32_t len,
                             uint32_t& out_type, std::vector<uint8_t>& out_payload, int timeout_ms) {
    std::lock_guard<std::mutex> lock_s(send_mutex_);
    if (fd_ < 0) return false;

    // Добавить session_id если не нулевой
    uint32_t wire_type = type;
    std::vector<uint8_t> combined;

    if (session_id_ != 0) {
        wire_type |= biocore_proto::MSG_FLAG_SESSION;
        combined.resize(4 + len);
        combined[0] = session_id_ & 0xFF;
        combined[1] = (session_id_ >> 8) & 0xFF;
        combined[2] = (session_id_ >> 16) & 0xFF;
        combined[3] = (session_id_ >> 24) & 0xFF;
        if (len > 0) memcpy(combined.data() + 4, payload, len);
        payload = combined.data();
        len = (uint32_t)combined.size();
    }

    // Send request
    uint8_t header[8];
    header[0] = wire_type & 0xFF;
    header[1] = (wire_type >> 8) & 0xFF;
    header[2] = (wire_type >> 16) & 0xFF;
    header[3] = (wire_type >> 24) & 0xFF;
    header[4] = len & 0xFF;
    header[5] = (len >> 8) & 0xFF;
    header[6] = (len >> 16) & 0xFF;
    header[7] = (len >> 24) & 0xFF;

    if (!writeExact(header, 8)) return false;
    if (len > 0 && !writeExact(payload, len)) return false;

    // Read response (under recv_mutex_ to protect against concurrent recvMessage)
    std::lock_guard<std::mutex> lock_r(recv_mutex_);

    // Читаем сообщения, пропуская push-фреймы (STATE_FRAME, STATE_FRAME_DELTA)
    while (true) {
        uint8_t resp_header[8];
        if (!readExact(resp_header, 8, timeout_ms)) return false;

        out_type = (uint32_t)resp_header[0] | ((uint32_t)resp_header[1] << 8) |
                   ((uint32_t)resp_header[2] << 16) | ((uint32_t)resp_header[3] << 24);
        uint32_t plen = (uint32_t)resp_header[4] | ((uint32_t)resp_header[5] << 8) |
                        ((uint32_t)resp_header[6] << 16) | ((uint32_t)resp_header[7] << 24);

        // Если это push-фрейм — скипаем его и читаем дальше
        if (out_type == biocore_proto::MSG_STATE_FRAME || out_type == biocore_proto::MSG_STATE_FRAME_DELTA) {
            if (plen > 0) {
                std::vector<uint8_t> discard(plen);
                if (!readExact(discard.data(), plen, timeout_ms)) return false;
            }
            continue;
        }

        out_payload.resize(plen);
        if (plen > 0) {
            if (!readExact(out_payload.data(), plen, timeout_ms)) return false;
        }
        return true;
    }
}

bool IpcClient::recvMessage(uint32_t& out_type, std::vector<uint8_t>& out_payload, int timeout_ms) {
    std::lock_guard<std::mutex> lock(recv_mutex_);
    if (fd_ < 0) return false;

    uint8_t header[8];
    if (!readExact(header, 8, timeout_ms)) return false;

    out_type = (uint32_t)header[0] | ((uint32_t)header[1] << 8) |
               ((uint32_t)header[2] << 16) | ((uint32_t)header[3] << 24);
    uint32_t plen = (uint32_t)header[4] | ((uint32_t)header[5] << 8) |
                    ((uint32_t)header[6] << 16) | ((uint32_t)header[7] << 24);

    out_payload.resize(plen);
    if (plen > 0) {
        if (!readExact(out_payload.data(), plen, timeout_ms)) return false;
    }
    return true;
}
