// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
// neuroml_import.h — импорт NeuroML v2 в .bion-модель Studio
#include "data_model.h"
#include <string>

// Импортировать NeuroML-файл, заполнить модель.
// Возвращает true при успехе, false с сообщением в err.
bool ImportNeuroML(const char* filename, NetworkModel& model, std::string& err);
