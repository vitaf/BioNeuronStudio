// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include <atomic>
#include <cstdint>
#include <string>

namespace NetUtil {

// Инициализация libcurl (потокобезопасная). Вызвать при старте приложения.
void InitCurl();

// POST-запрос (JSON). body отправляется, response_body заполняется ответом.
// ca_cert_path — путь к PEM-файлу самоподписного сертификата.
// Возвращает HTTP-код (200-299 = успех), 0 = ошибка соединения.
int HttpsPost(const std::string& url,
              const std::string& auth_header,     // "X-Api-Key: xxx"
              const std::string& body,            // JSON тело запроса
              std::string& response_body,         // ответ сервера
              std::string& error,                 // описание ошибки
              const char* ca_cert_path = nullptr, // PEM-файл сертификата
              int connect_timeout_sec = 5,
              int total_timeout_sec = 10,
              bool skip_ssl_verify = false);

// Скачивание файла с прогрессом.
// progress_percent обновляется атомарно (0-100).
// Возвращает HTTP-код (200-299 = успех).
int HttpsDownload(const std::string& url,
                  const std::string& auth_header,
                  const std::string& dest_path,
                  std::atomic<int>& progress_percent,
                  uint64_t expected_size,
                  std::string& error,
                  const char* ca_cert_path = nullptr,
                  int connect_timeout_sec = 5,
                  int total_timeout_sec = 300,
                  bool skip_ssl_verify = false);

} // namespace NetUtil
