// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include "bion_format_studio.h"
#include <string>
#include <functional>

// ── Формат .bion v3 — полная совместимость с BioNeuronCore ─────────────

// Коллбэк прогресса: percent 0..100, описание этапа
using ProgressCb = std::function<void(int, const char*)>;

// Основные функции (сохраняем обратную совместимость имён)
bool SaveNetwork(const NetworkModel& model, const std::string& path,
                 ProgressCb progress = nullptr);
bool LoadNetwork(NetworkModel& model, const std::string& path);

// Коллбэк прокачки UI-событий при загрузке
void SetSerializationPollCallback(void (*cb)());

// Расширенные функции (новый API)
int  studio_load_bion(const char* filename, NetworkModel* model, std::string& error_msg);
int  studio_save_bion(const char* filename, const NetworkModel* model,
                      ProgressCb progress = nullptr);
int  studio_check_bion(const char* filename, BionNetworkHeader* header_out);

// Расширение Studio (дописывается в конец .bion после стандартных данных)
#pragma pack(push, 1)
struct StudioExtension {
    uint32_t magic;             // "STUD" = 0x44555453
    uint32_t version;           // 1
    uint8_t  visual_mode;       // VisualMode enum
    uint8_t  show_vm_heatmap;
    uint8_t  show_ion_map;
    int32_t  selected_ion;
    uint8_t  show_nt_map;
    int32_t  selected_nt;
    uint32_t selected_id;
    uint32_t reserved[3];
};
#pragma pack(pop)
constexpr uint32_t STUDIO_EXT_MAGIC   = 0x44555453;  // "STUD" little-endian
constexpr uint32_t STUDIO_EXT_VERSION = 1;

// Маркер JSON-расширения с популяциями (идёт после StudioExtension)
constexpr uint32_t STUDIO_JSON_MARKER = 0x4E4F534A;  // "JSON" little-endian

// Вспомогательные
void rebuild_neuron_tree(NetworkModel& model);
void rebuild_population_tree(NetworkModel& model);
const char* bion_mode_name(uint8_t mode);
