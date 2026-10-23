// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// neuroml_export.h — экспорт .bion-модели в NeuroML v2
#include "data_model.h"
#include <string>

// Экспортировать модель в единый NeuroML-файл (монолит).
// Возвращает true при успехе, false с сообщением в err.
bool ExportNeuroML(const NetworkModel& model, const char* filename, std::string& err);

// Экспортировать модель с разбиением на файлы:
//   base_name.net.nml   — сеть с <include href="..."/>
//   base_name.cell.nml  — определения клеток
//   base_name.chan.nml  — определения ионных каналов
// Возвращает true при успехе.
bool ExportNeuroMLSplit(const NetworkModel& model, const char* base_name, std::string& err);
