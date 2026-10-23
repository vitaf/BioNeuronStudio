// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Продвинутые тесты NeuroML: популяции, синапсы, разбитый экспорт, backward compat
#include <gtest/gtest.h>
#include "neuroml_import.h"
#include "neuroml_export.h"
#include "serialization.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <string>

#ifndef MINDCopy_ROOT
#define MINDCopy_ROOT "/home/vitaf/workarea/develop/MindCopy"
#endif
#define NML_DIR MINDCopy_ROOT "/examples/neuroml"

// ── Вспомогательные ────────────────────────────────────────────────────────

static int countSynapses(const NetworkModel& m) { return (int)m.synapses.size(); }
static int countNeurons(const NetworkModel& m) { return (int)m.neurons.size(); }
static int countPopulations(const NetworkModel& m) { return (int)m.populations.size(); }

// ═══════════════════════════════════════════════════════════════════════
// Популяции: импорт HHSmall (сеть с 3 нейронами PYR + синапсы)
// ═══════════════════════════════════════════════════════════════════════

TEST(NeuroML_Advanced, HHSmall_PopulationCount) {
    NetworkModel m;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HHSmall.net.nml", m, err)) << err;
    // 3 инстанса PYR, каждый с 1 сегментом (сома) = 3 сегмента
    EXPECT_GE(countNeurons(m), 3) << "Should have at least 3 PYR neurons";
    EXPECT_GE(countPopulations(m), 1) << "Should have at least 1 population";
    // Проверяем популяцию PYR
    bool found_pyr = false;
    for (auto& p : m.populations) {
        if (p.name == "PYR") {
            found_pyr = true;
            EXPECT_EQ(p.neuron_count, 3u);
            EXPECT_EQ(p.size, 3u);
        }
    }
    EXPECT_TRUE(found_pyr) << "PYR population not found";
}

TEST(NeuroML_Advanced, HHSmall_HasSynapses) {
    NetworkModel m;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HHSmall.net.nml", m, err)) << err;
    // HHSmall имеет 6 connectionWD в projection — проверяем что синапсы созданы
    int n_syn = countSynapses(m);
    EXPECT_GT(n_syn, 0) << "HHSmall should have synapses, got " << n_syn
                         << " (check XPath resolution)";
}

TEST(NeuroML_Advanced, HHSmall_Roundtrip) {
    NetworkModel m1;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HHSmall.net.nml", m1, err)) << err;
    int n1 = countNeurons(m1);
    int s1 = countSynapses(m1);
    int p1 = countPopulations(m1);

    // Сохранить .bion → загрузить
    const char* tmp = "/tmp/test_hhsmall_roundtrip.bion";
    ASSERT_TRUE(SaveNetwork(m1, tmp));
    NetworkModel m2;
    ASSERT_GE(studio_load_bion(tmp, &m2, err), 0) << err;
    remove(tmp);

    EXPECT_EQ(countNeurons(m2), n1);
    // Синапсы могут не сохраниться если популяции не были восстановлены
    // (пока нет V2 — популяции не сериализуются, синапсы сохраняются)
    EXPECT_EQ(countSynapses(m2), s1);

    // Экспорт → импорт
    const char* tmp_nml = "/tmp/test_hhsmall_roundtrip.nml";
    ASSERT_TRUE(ExportNeuroML(m2, tmp_nml, err)) << err;
    NetworkModel m3;
    ASSERT_TRUE(ImportNeuroML(tmp_nml, m3, err)) << err;
    remove(tmp_nml);

    EXPECT_GE(countNeurons(m3), 1);
}

// ═══════════════════════════════════════════════════════════════════════
// Разбитый экспорт: .cell.nml + .chan.nml + .net.nml
// ═══════════════════════════════════════════════════════════════════════

TEST(NeuroML_Advanced, SplitExport_CreatesFiles) {
    NetworkModel m;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HHSmall.net.nml", m, err)) << err;

    const char* base = "/tmp/test_split_export";
    ASSERT_TRUE(ExportNeuroMLSplit(m, base, err)) << err;

    // Проверяем что файлы созданы и не пусты
    auto check_file = [](const char* path) {
        FILE* f = fopen(path, "rb");
        if (!f) return false;
        fseek(f, 0, SEEK_END);
        long sz = ftell(f);
        fclose(f);
        return sz > 50;
    };

    EXPECT_TRUE(check_file("/tmp/test_split_export.net.nml"));
    EXPECT_TRUE(check_file("/tmp/test_split_export.cell.nml"));
    EXPECT_TRUE(check_file("/tmp/test_split_export.chan.nml"));

    // Импортируем главный файл сети (с include)
    NetworkModel m2;
    ASSERT_TRUE(ImportNeuroML("/tmp/test_split_export.net.nml", m2, err)) << err;
    EXPECT_GE(countNeurons(m2), 1);

    // Чистим
    remove("/tmp/test_split_export.net.nml");
    remove("/tmp/test_split_export.cell.nml");
    remove("/tmp/test_split_export.chan.nml");
}

// ═══════════════════════════════════════════════════════════════════════
// Backward compat: старый .bion (без V2) загружается без ошибок
// ═══════════════════════════════════════════════════════════════════════

TEST(NeuroML_Advanced, BackwardCompat_OldBion) {
    // Создаём простую модель и сохраняем
    NetworkModel m1;
    m1.create_segment({0, 0, 0}, SegmentType::SOMA);
    m1.create_segment({10, 0, 0}, SegmentType::DENDRITE);

    // Добавляем связь
    IntraConnection conn;
    conn.segment_a = m1.segments[0].id;
    conn.segment_b = m1.segments[1].id;
    m1.connections.push_back(conn);

    const char* tmp = "/tmp/test_backward_compat.bion";
    ASSERT_TRUE(SaveNetwork(m1, tmp));

    // Загружаем
    NetworkModel m2;
    std::string err;
    ASSERT_GE(studio_load_bion(tmp, &m2, err), 0) << err;
    remove(tmp);

    EXPECT_EQ(m2.segments.size(), 2u);
    EXPECT_GE(m2.neurons.size(), 1u);
    // Без V2-расширения популяции должны быть перестроены
    EXPECT_GE(m2.populations.size(), 1u);
}

// ═══════════════════════════════════════════════════════════════════════
// Множественные популяции: HybridSmall (HH + Izhi)
// ═══════════════════════════════════════════════════════════════════════

TEST(NeuroML_Advanced, HybridSmall_Populations) {
    NetworkModel m;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HybridSmall.net.nml", m, err)) << err;

    // HybridSmall: PYR_HH (3 клетки с морфологией) + PYR_Izhi (3 абстр. — без сегментов)
    EXPECT_GE(countNeurons(m), 3) << "Should have at least 3 HH neurons (Izhi skipped)";
    EXPECT_GE(countPopulations(m), 1);

    bool found_hh = false;
    for (auto& p : m.populations) {
        if (p.name == "PYR_HH") { found_hh = true; break; }
    }
    EXPECT_TRUE(found_hh) << "PYR_HH population not found";
}

// ═══════════════════════════════════════════════════════════════════════
// Восстановление популяций при загрузке .bion
// ═══════════════════════════════════════════════════════════════════════

TEST(NeuroML_Advanced, PopulationSerialization_Roundtrip) {
    NetworkModel m1;
    std::string err;
    ASSERT_TRUE(ImportNeuroML(NML_DIR "/networks/HHSmall.net.nml", m1, err)) << err;

    int pop_count_before = countPopulations(m1);

    const char* tmp = "/tmp/test_pop_serialization.bion";
    ASSERT_TRUE(SaveNetwork(m1, tmp));

    NetworkModel m2;
    ASSERT_GE(studio_load_bion(tmp, &m2, err), 0) << err;
    remove(tmp);

    // Популяции должны пережить save→load через JSON-расширение
    EXPECT_GE(countPopulations(m2), 1) << "Should have at least 1 population after reload";
    EXPECT_EQ(countNeurons(m2), countNeurons(m1));
    EXPECT_EQ(countSynapses(m2), countSynapses(m1));
}
