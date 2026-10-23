// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты HistoryBuffer: кольцевой буфер, CSV-экспорт
#include <gtest/gtest.h>
#include "history_buffer.h"
#include <cstdio>

// ═══════════════════════════════════════════════════════════════════
// Добавление точки данных
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, AddDataPoint) {
    SegmentHistory h;
    h.addDataPoint(0, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);

    EXPECT_EQ(h.ticks.size(), 1u);
    EXPECT_EQ(h.vm.size(), 1u);
    EXPECT_EQ(h.na.size(), 1u);
    EXPECT_EQ(h.k.size(), 1u);
    EXPECT_EQ(h.ca.size(), 1u);
    EXPECT_EQ(h.cl.size(), 1u);

    EXPECT_EQ(h.ticks.front(), 0u);
    EXPECT_FLOAT_EQ(h.vm.front(), -65.0f);
    EXPECT_FLOAT_EQ(h.na.front(), 15.0f);
    EXPECT_FLOAT_EQ(h.k.front(), 140.0f);
    EXPECT_FLOAT_EQ(h.ca.front(), 0.0001f);
    EXPECT_FLOAT_EQ(h.cl.front(), 10.0f);
}

// ═══════════════════════════════════════════════════════════════════
// Множественное добавление
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, MultiplePoints) {
    SegmentHistory h;
    for (int i = 0; i < 100; i++) {
        h.addDataPoint(i, -65.0f + i * 0.1f, 15.0f, 140.0f, 0.0001f, 10.0f);
    }
    EXPECT_EQ(h.ticks.size(), 100u);
    EXPECT_EQ(h.ticks.front(), 0u);
    EXPECT_EQ(h.ticks.back(), 99u);
}

// ═══════════════════════════════════════════════════════════════════
// Лимит MAX_POINTS (10000) — старые данные вытесняются
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, MaxPointsLimit) {
    SegmentHistory h;
    size_t N = SegmentHistory::MAX_POINTS + 500;
    for (size_t i = 0; i < N; i++) {
        h.addDataPoint((uint32_t)i, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);
    }

    // Размер не должен превышать MAX_POINTS
    EXPECT_LE(h.ticks.size(), SegmentHistory::MAX_POINTS);
    EXPECT_EQ(h.ticks.size(), SegmentHistory::MAX_POINTS);

    // Первый элемент должен быть вытеснен
    EXPECT_EQ(h.ticks.front(), (uint32_t)(N - SegmentHistory::MAX_POINTS));
    // Последний — самый новый
    EXPECT_EQ(h.ticks.back(), (uint32_t)(N - 1));
}

// ═══════════════════════════════════════════════════════════════════
// clear() очищает все буферы
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, Clear) {
    SegmentHistory h;
    h.addDataPoint(0, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);
    h.addDataPoint(1, -64.0f, 16.0f, 139.0f, 0.0002f, 11.0f);

    EXPECT_FALSE(h.ticks.empty());
    h.clear();
    EXPECT_TRUE(h.ticks.empty());
    EXPECT_TRUE(h.vm.empty());
    EXPECT_TRUE(h.na.empty());
    EXPECT_TRUE(h.k.empty());
    EXPECT_TRUE(h.ca.empty());
    EXPECT_TRUE(h.cl.empty());
}

// ═══════════════════════════════════════════════════════════════════
// CSV-экспорт с данными
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, ExportCSV) {
    SegmentHistory h;
    h.addDataPoint(0, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);
    h.addDataPoint(1, -64.5f, 15.5f, 139.5f, 0.00015f, 10.5f);

    const char* path = "/tmp/test_history_export.csv";
    EXPECT_TRUE(h.exportCSV(path));

    // Проверяем содержимое
    FILE* f = fopen(path, "r");
    ASSERT_NE(f, nullptr);
    char header[256];
    ASSERT_TRUE(fgets(header, sizeof(header), f));
    EXPECT_STREQ(header, "Tick,Vm,Na,K,Ca,Cl\n");

    char line1[256];
    ASSERT_TRUE(fgets(line1, sizeof(line1), f));
    // Порядок: tick,vm,na,k,ca,cl
    EXPECT_STREQ(line1, "0,-65,15,140,0.0001,10\n");

    char line2[256];
    ASSERT_TRUE(fgets(line2, sizeof(line2), f));
    EXPECT_STREQ(line2, "1,-64.5,15.5,139.5,0.00015,10.5\n");

    fclose(f);
    remove(path);
}

// ═══════════════════════════════════════════════════════════════════
// CSV-экспорт пустого буфера
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, ExportCSVEmpty) {
    SegmentHistory h;
    const char* path = "/tmp/test_history_empty.csv";
    EXPECT_TRUE(h.exportCSV(path));

    FILE* f = fopen(path, "r");
    ASSERT_NE(f, nullptr);
    char header[256];
    ASSERT_TRUE(fgets(header, sizeof(header), f));
    EXPECT_STREQ(header, "Tick,Vm,Na,K,Ca,Cl\n");

    // Больше ничего нет
    char extra[256] = "";
    EXPECT_EQ(fgets(extra, sizeof(extra), f), nullptr);

    fclose(f);
    remove(path);
}

// ═══════════════════════════════════════════════════════════════════
// CSV-экспорт в невалидный путь
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, ExportCSVInvalidPath) {
    SegmentHistory h;
    h.addDataPoint(0, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);
    EXPECT_FALSE(h.exportCSV("/nonexistent_dir/should_fail.csv"));
}

// ═══════════════════════════════════════════════════════════════════
// Размеры deque синхронизированы после вытеснения
// ═══════════════════════════════════════════════════════════════════
TEST(HistoryBuffer, DequesStaySynchronized) {
    SegmentHistory h;
    size_t N = SegmentHistory::MAX_POINTS + 1000;
    for (size_t i = 0; i < N; i++) {
        h.addDataPoint((uint32_t)i, -65.0f, 15.0f, 140.0f, 0.0001f, 10.0f);
    }
    EXPECT_EQ(h.ticks.size(), h.vm.size());
    EXPECT_EQ(h.vm.size(), h.na.size());
    EXPECT_EQ(h.na.size(), h.k.size());
    EXPECT_EQ(h.k.size(), h.ca.size());
    EXPECT_EQ(h.ca.size(), h.cl.size());
}
