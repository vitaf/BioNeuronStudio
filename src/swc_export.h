// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// swc_export.h — Экспорт модели в формат SWC (ASCII, 7 колонок)
// Сома: type=1, Аксон: type=2, Дендрит: type=3, Пресинапс/Постсинапс: type=5

#pragma once
#include "data_model.h"
#include <string>

bool ExportSWC(const NetworkModel& model, const char* filename, std::string& err);
