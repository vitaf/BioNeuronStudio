// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include "net_util.h"
#include <curl/curl.h>
#include <unistd.h>
#include <cstdio>
#include <cstring>

namespace NetUtil {

static bool curl_initialized = false;

void InitCurl() {
    if (!curl_initialized) {
        curl_global_init(CURL_GLOBAL_ALL);
        curl_initialized = true;
    }
}

// Callback для записи ответа в std::string
static size_t WriteToString(void* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* s = static_cast<std::string*>(userdata);
    s->append(static_cast<const char*>(ptr), size * nmemb);
    return size * nmemb;
}

// Callback для записи в файл
static size_t WriteToFile(void* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* f = static_cast<FILE*>(userdata);
    return fwrite(ptr, size, nmemb, f);
}

// Callback для прогресса загрузки
struct ProgressCtx {
    std::atomic<int>* pct;
    uint64_t expected;
};
static int ProgressCallback(void* clientp, curl_off_t dltotal, curl_off_t dlnow,
                            curl_off_t /*ultotal*/, curl_off_t /*ulnow*/) {
    auto* ctx = static_cast<ProgressCtx*>(clientp);
    if (dltotal > 0) {
        int p = static_cast<int>((dlnow * 100) / dltotal);
        ctx->pct->store(p, std::memory_order_relaxed);
    }
    return 0; // продолжаем
}

static curl_slist* SetupCommonOptions(CURL* curl, const std::string& auth_header,
                               const char* ca_cert_path, int connect_timeout, int total_timeout,
                               bool skip_ssl_verify) {
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, (long)connect_timeout);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, (long)total_timeout);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "BioNeuronStudio/1.0");

    // Заголовки
    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json");
    headers = curl_slist_append(headers, auth_header.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    // SSL
    if (skip_ssl_verify) {
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
    } else {
        if (ca_cert_path && ca_cert_path[0]) {
            curl_easy_setopt(curl, CURLOPT_CAINFO, ca_cert_path);
        } else {
            // Fallback: системный CA-бандл Ubuntu/Debian
            if (access("/etc/ssl/certs/ca-certificates.crt", R_OK) == 0)
                curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/ssl/certs/ca-certificates.crt");
            else if (access("/etc/pki/tls/certs/ca-bundle.crt", R_OK) == 0)
                curl_easy_setopt(curl, CURLOPT_CAINFO, "/etc/pki/tls/certs/ca-bundle.crt");
        }
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
    }
    return headers;
}

int HttpsPost(const std::string& url,
              const std::string& auth_header,
              const std::string& body,
              std::string& response_body,
              std::string& error,
              const char* ca_cert_path,
              int connect_timeout_sec,
              int total_timeout_sec,
              bool skip_ssl_verify) {
    InitCurl();
    CURL* curl = curl_easy_init();
    if (!curl) { error = "curl_easy_init failed"; return 0; }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long)body.size());
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteToString);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response_body);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTREDIR, (long)(CURL_REDIR_POST_ALL & ~CURL_REDIR_POST_303));
    curl_slist* headers = SetupCommonOptions(curl, auth_header, ca_cert_path, connect_timeout_sec, total_timeout_sec, skip_ssl_verify);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (res != CURLE_OK) {
        error = std::string(curl_easy_strerror(res)) + " (url: " + url + ")";
        return 0;
    }
    return static_cast<int>(http_code);
}

int HttpsDownload(const std::string& url,
                  const std::string& auth_header,
                  const std::string& dest_path,
                  std::atomic<int>& progress_percent,
                  uint64_t expected_size,
                  std::string& error,
                  const char* ca_cert_path,
                  int connect_timeout_sec,
                  int total_timeout_sec,
                  bool skip_ssl_verify) {
    InitCurl();
    CURL* curl = curl_easy_init();
    if (!curl) { error = "curl_easy_init failed"; return 0; }

    FILE* f = fopen(dest_path.c_str(), "wb");
    if (!f) { error = "Cannot open file: " + dest_path; curl_easy_cleanup(curl); return 0; }

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, WriteToFile);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, f);
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_slist* dl_headers = SetupCommonOptions(curl, auth_header, ca_cert_path, connect_timeout_sec, total_timeout_sec, skip_ssl_verify);

    // Прогресс
    ProgressCtx ctx{&progress_percent, expected_size};
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, ProgressCallback);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);

    CURLcode res = curl_easy_perform(curl);
    long http_code = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);
    curl_slist_free_all(dl_headers);
    curl_easy_cleanup(curl);
    fclose(f);

    if (res != CURLE_OK) {
        error = curl_easy_strerror(res);
        return 0;
    }
    progress_percent.store(100, std::memory_order_relaxed);
    return static_cast<int>(http_code);
}

} // namespace NetUtil
