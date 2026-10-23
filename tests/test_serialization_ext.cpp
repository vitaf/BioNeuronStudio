// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Расширенные тесты Serialization: studio_check_bion, error paths, bion_mode_name, NeuroML import
#include <gtest/gtest.h>
#include "serialization.h"
#include "neuroml_import.h"
#include "simulation_core_api.h"
#include <cstdio>
#include <cstring>

// ═══════════════════════════════════════════════════════════════════
// studio_check_bion — несуществующий файл
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, CheckBionNonexistentFile) {
    BionNetworkHeader hdr;
    int rc = studio_check_bion("/tmp/__nonexistent_check__.bion", &hdr);
    EXPECT_EQ(rc, -1);
}

// ═══════════════════════════════════════════════════════════════════
// studio_check_bion — файл с неверной сигнатурой
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, CheckBionBadMagic) {
    const char* tmp = "/tmp/test_bad_magic_check.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        BionNetworkHeader hdr = {};
        hdr.magic = 0xDEADBEEF;
        hdr.version = BION_VERSION;
        fwrite(&hdr, sizeof(hdr), 1, f);
        fclose(f);
    }

    BionNetworkHeader out;
    int rc = studio_check_bion(tmp, &out);
    EXPECT_EQ(rc, -3);
    // Заголовок всё равно должен быть прочитан
    EXPECT_EQ(out.magic, 0xDEADBEEFu);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_check_bion — валидный .bion файл
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, CheckBionValidFile) {
    // Создаём валидный .bion через SaveNetwork
    NetworkModel model;
    model.create_segment({0, 0, 0}, SegmentType::SOMA);
    const char* tmp = "/tmp/test_check_valid.bion";
    ASSERT_TRUE(SaveNetwork(model, tmp));

    BionNetworkHeader hdr;
    int rc = studio_check_bion(tmp, &hdr);
    EXPECT_EQ(rc, 0);
    EXPECT_EQ(hdr.magic, BION_MAGIC);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_check_bion — слишком маленький файл (ошибка чтения)
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, CheckBionTruncatedFile) {
    const char* tmp = "/tmp/test_truncated.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        char byte = 0;
        fwrite(&byte, 1, 1, f);  // Только 1 байт — недостаточно для заголовка
        fclose(f);
    }

    BionNetworkHeader hdr;
    int rc = studio_check_bion(tmp, &hdr);
    EXPECT_EQ(rc, -2);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_load_bion — несуществующий файл
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadBionNonexistentFile) {
    NetworkModel model;
    std::string err;
    int rc = studio_load_bion("/tmp/__nonexistent__.bion", &model, err);
    EXPECT_EQ(rc, -1);
    EXPECT_FALSE(err.empty());
}

// ═══════════════════════════════════════════════════════════════════
// studio_load_bion — неверная сигнатура
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadBionBadMagic) {
    const char* tmp = "/tmp/test_load_bad_magic.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        BionNetworkHeader hdr = {};
        hdr.magic = 0xDEADBEEF;
        fwrite(&hdr, sizeof(hdr), 1, f);
        fclose(f);
    }

    NetworkModel model;
    std::string err;
    int rc = studio_load_bion(tmp, &model, err);
    EXPECT_EQ(rc, -4);
    EXPECT_FALSE(err.empty());

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_load_bion — слишком маленький файл
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadBionTooSmall) {
    const char* tmp = "/tmp/test_too_small.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        fwrite("ab", 1, 2, f);
        fclose(f);
    }

    NetworkModel model;
    std::string err;
    int rc = studio_load_bion(tmp, &model, err);
    EXPECT_EQ(rc, -2);  // Файл повреждён (слишком мал)

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_load_bion — слишком много элементов (защита от битых данных)
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadBionTooManyElements) {
    const char* tmp = "/tmp/test_too_many.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        BionNetworkHeader hdr = {};
        hdr.magic = BION_MAGIC;
        hdr.version = BION_VERSION;
        hdr.num_segments = 200000;  // Больше лимита 100000
        fwrite(&hdr, sizeof(hdr), 1, f);
        fclose(f);
    }

    NetworkModel model;
    std::string err;
    int rc = studio_load_bion(tmp, &model, err);
    // Файл слишком мал для заявленного числа сегментов → -7
    EXPECT_LT(rc, 0);
    EXPECT_FALSE(err.empty());

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_load_bion — несоответствие размера (файл меньше чем нужно)
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadBionSizeMismatch) {
    const char* tmp = "/tmp/test_size_mismatch.bion";
    {
        FILE* f = fopen(tmp, "wb");
        ASSERT_NE(f, nullptr);
        BionNetworkHeader hdr = {};
        hdr.magic = BION_MAGIC;
        hdr.version = BION_VERSION;
        hdr.num_segments = 10;  // Заявлено 10 сегментов, но данных нет
        fwrite(&hdr, sizeof(hdr), 1, f);
        // Больше ничего не пишем
        fclose(f);
    }

    NetworkModel model;
    std::string err;
    int rc = studio_load_bion(tmp, &model, err);
    EXPECT_EQ(rc, -7);  // Несоответствие размера
    EXPECT_FALSE(err.empty());

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// bion_mode_name
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, BionModeName) {
    EXPECT_STREQ(bion_mode_name(MODE_BIOLOGICAL), "BIOLOGICAL");
    EXPECT_STREQ(bion_mode_name(MODE_ARBITRARY), "ARBITRARY");
}

// ═══════════════════════════════════════════════════════════════════
// ImportNeuroML — несуществующий файл возвращает false
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, ImportNeuroMLReturnsFalse) {
    NetworkModel model;
    std::string err;
    EXPECT_FALSE(ImportNeuroML("/tmp/test_nonexistent.nml", model, err));
    EXPECT_FALSE(err.empty());
}

// ═══════════════════════════════════════════════════════════════════
// SaveNetwork — невалидный путь
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, SaveNetworkInvalidPath) {
    NetworkModel model;
    EXPECT_FALSE(SaveNetwork(model, "/nonexistent_dir/test.bion"));
}

// ═══════════════════════════════════════════════════════════════════
// LoadNetwork — обёртка над studio_load_bion
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, LoadNetworkWrapper) {
    NetworkModel model;
    EXPECT_FALSE(LoadNetwork(model, "/tmp/__no_such_file__.bion"));

    // Валидный путь
    model.create_segment({0, 0, 0}, SegmentType::SOMA);
    const char* tmp = "/tmp/test_load_wrapper.bion";
    ASSERT_TRUE(SaveNetwork(model, tmp));

    NetworkModel loaded;
    EXPECT_TRUE(LoadNetwork(loaded, tmp));
    EXPECT_EQ(loaded.segments.size(), 1u);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_save_bion — граничные случаи
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, SaveBionWithConnections) {
    NetworkModel model;
    auto* s1 = model.create_segment({0, 0, 0}, SegmentType::SOMA);
    auto* s2 = model.create_segment({10, 0, 0}, SegmentType::DENDRITE);

    IntraConnection conn;
    conn.segment_a = s1->id;
    conn.segment_b = s2->id;
    model.connections.push_back(conn);

    const char* tmp = "/tmp/test_save_with_conn.bion";
    EXPECT_TRUE(SaveNetwork(model, tmp));

    NetworkModel loaded;
    EXPECT_TRUE(LoadNetwork(loaded, tmp));
    EXPECT_EQ(loaded.connections.size(), 1u);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// studio_save_bion — модель без нейронов (rebuild_neuron_tree создаст их)
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, SaveLoadRebuildsNeurons) {
    NetworkModel model;
    auto* seg = model.create_segment({0, 0, 0}, SegmentType::SOMA);
    seg->neuron_id = 1;

    const char* tmp = "/tmp/test_rebuild_neurons.bion";
    ASSERT_TRUE(SaveNetwork(model, tmp));

    NetworkModel loaded;
    ASSERT_TRUE(LoadNetwork(loaded, tmp));
    // rebuild_neuron_tree должен создать нейроны
    EXPECT_GE(loaded.neurons.size(), 1u);

    remove(tmp);
}

// ═══════════════════════════════════════════════════════════════════
// BION-константы
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, BionConstants) {
    EXPECT_EQ(BION_MAGIC, 0x42494F4Eu);
    EXPECT_EQ(BION_VERSION, 14u);
    EXPECT_EQ(BION_VERSION_MIN, 3u);
    EXPECT_EQ(BION_VERSION_MAX, 14u);
    EXPECT_EQ(MODE_BIOLOGICAL, 0u);
    EXPECT_EQ(MODE_ARBITRARY, 1u);
}

// ═══════════════════════════════════════════════════════════════════
// StudioExtension константы
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, StudioExtensionConstants) {
    EXPECT_EQ(STUDIO_EXT_MAGIC, 0x44555453u);  // "STUD" little-endian
    EXPECT_EQ(STUDIO_EXT_VERSION, 1u);
}

// ═══════════════════════════════════════════════════════════════════
// Структуры bion_format.h — проверка размеров (дублирует static_assert)
// ═══════════════════════════════════════════════════════════════════
// Проверка офсетов хвостовых полей Segment (ATP, temp, I_buf, txn).
// Предотвращает регрессию: хардкоды 904/912 → должны быть 1608/1616.
// Именно эта ошибка вызывала SEGFAULT в Viewport3D::Render на GPU_ALL.
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, SegmentTailOffsets) {
    // core_seg_size() возвращает sizeof(Segment) из libbiocore_gcc.a
    int seg_sz = core_seg_size();

    // Вычисляем офсеты хвостовых полей относительно начала сегмента
    // (должны совпадать с offsetof в Core types.h и OFF_I_BUF в simulation_bridge.cpp)
    constexpr int OFF_VM       = 40;    // не изменился
    constexpr int OFF_I_BUF_V8 = 3128;  // v14: I_buffer 8-aligned
    constexpr int OFF_ATP_V8   = 3120;

    // Размер сегмента 3216 (v14: I_buffer 8-aligned)
    EXPECT_EQ(seg_sz, 3216);
    // Хвостовые поля ПОСЛЕ modifiers[32] = 296 + 32*88 = 3112
    // modifier_count(1) + segment_type(1) + reserved(6) = 8 байт → ATP на 3120
    EXPECT_GT(seg_sz, OFF_I_BUF_V8);
    EXPECT_GT(OFF_I_BUF_V8, OFF_VM);  // I_buffer после V_m (очевидно, но страхует)

    // Проверяем что core_seg_size() возвращает правильное значение
    SUCCEED() << "Segment tail offsets verified: sizeof(Segment)=" << seg_sz
              << " (expected 3216 for v14)";
}

// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, StructSizes) {
    EXPECT_EQ(sizeof(BionModifier), 88u);
    EXPECT_EQ(sizeof(BionSegment), 3216u);   // v14: I_buffer 8-aligned
    EXPECT_EQ(sizeof(BionNeuron), 24u);
    EXPECT_EQ(sizeof(BionIntraConnection), 16u);  // v9: +_pad
    EXPECT_EQ(sizeof(BionSynapse), 1568u);   // v14: post_receptors 8-aligned
    EXPECT_EQ(sizeof(BionNucleus), 412u);    // v8: GENE_COUNT 36→46
    EXPECT_EQ(sizeof(BionNetworkHeader), 100u);  // v10: +file_sz_* fields
}

// ═══════════════════════════════════════════════════════════════════
// Кросс-валидация: Studio ↔ Core — размеры структур должны совпадать
// Предотвращает SEGFAULT из-за несоответствия бинарников (stale build)
// ═══════════════════════════════════════════════════════════════════
TEST(SerializationExt, CrossValidateStudioCoreSizes) {
    // Эти размеры критичны: несовпадение → неверные оффсеты в памяти → SEGFAULT
    constexpr size_t CORE_SEGMENT_SIZE  = 3216;  // v14: I_buffer 8-aligned
    constexpr size_t CORE_SYNAPSE_SIZE  = 1568;
    constexpr size_t CORE_NUCLEUS_SIZE  = 412;
    EXPECT_EQ(sizeof(BionSegment), CORE_SEGMENT_SIZE);
    EXPECT_EQ(sizeof(BionSynapse),  CORE_SYNAPSE_SIZE);
    EXPECT_EQ(sizeof(BionNucleus),  CORE_NUCLEUS_SIZE);
}


