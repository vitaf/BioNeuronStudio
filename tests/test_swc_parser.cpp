// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты SWC-парсера: разбор файлов, метрики, поиск точек
#include <gtest/gtest.h>
#include "swc_parser.h"
#include <cstdio>
#include <cstring>

// Вспомогательная: создание временного SWC-файла
static std::string write_temp_swc(const char* content) {
    std::string path = "/tmp/test_swc_" + std::to_string(rand()) + ".swc";
    FILE* f = fopen(path.c_str(), "w");
    if (f) {
        fputs(content, f);
        fclose(f);
    }
    return path;
}

// ═══════════════════════════════════════════════════════════════════
// Парсинг валидного SWC
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, ParseValidFile) {
    const char* swc =
        "# SWC test neuron\n"
        "1 1 0.0 0.0 0.0 5.0 -1\n"
        "2 3 10.0 0.0 0.0 2.0 1\n"
        "3 3 20.0 0.0 0.0 1.5 2\n"
        "4 2 0.0 -10.0 0.0 1.0 1\n";
    std::string path = write_temp_swc(swc);

    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    ASSERT_EQ(m.points.size(), 4u);
    EXPECT_EQ(m.point_count, 4);

    // Первая точка
    EXPECT_EQ(m.points[0].index, 1);
    EXPECT_EQ(m.points[0].type, 1);   // soma
    EXPECT_FLOAT_EQ(m.points[0].x, 0.0f);
    EXPECT_FLOAT_EQ(m.points[0].y, 0.0f);
    EXPECT_FLOAT_EQ(m.points[0].z, 0.0f);
    EXPECT_FLOAT_EQ(m.points[0].radius, 5.0f);
    EXPECT_EQ(m.points[0].parent, -1);

    // Вторая точка
    EXPECT_EQ(m.points[1].index, 2);
    EXPECT_EQ(m.points[1].type, 3);   // basal dendrite
    EXPECT_FLOAT_EQ(m.points[1].x, 10.0f);
    EXPECT_FLOAT_EQ(m.points[1].radius, 2.0f);
    EXPECT_EQ(m.points[1].parent, 1);
}

// ═══════════════════════════════════════════════════════════════════
// Парсинг пустого файла / несуществующего
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, ParseEmptyFile) {
    std::string path = write_temp_swc("");
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());
    EXPECT_TRUE(m.points.empty());
    EXPECT_EQ(m.point_count, 0);
}

TEST(SwcParser, ParseNonexistentFile) {
    SwcMorphology m = swc_parse("/tmp/__nonexistent_swc_file__.swc");
    EXPECT_TRUE(m.points.empty());
}

// ═══════════════════════════════════════════════════════════════════
// Комментарии и пустые строки игнорируются
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, IgnoresCommentsAndBlankLines) {
    const char* swc =
        "# Header comment\n"
        "# Another comment\n"
        "\n"
        "1 1 0 0 0 5 -1\n"
        "   \n"
        "2 3 10 0 0 2 1\n";
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    EXPECT_EQ(m.points.size(), 2u);
}

// ═══════════════════════════════════════════════════════════════════
// Строки с невалидным форматом пропускаются
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, SkipsMalformedLines) {
    const char* swc =
        "1 1 0 0 0 5 -1\n"
        "invalid line without numbers\n"
        "2 3 10 0 0 2 1\n";
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    EXPECT_EQ(m.points.size(), 2u);
}

// ═══════════════════════════════════════════════════════════════════
// Вычисление метрик (extent)
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, ComputeMetricsSimple) {
    const char* swc =
        "1 1 0 0 0 5 -1\n"     // сома (корень)
        "2 3 10 0 0 2 1\n"     // базальный дендрит (dist=10 от корня)
        "3 4 0 20 0 1.5 1\n";  // апикальный дендрит (dist=20 от корня)
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    // Корень (parent=-1) не добавляет длины
    // Точка 2: dist=10 от 1, type=3 → basal_extent
    // Точка 3: dist=20 от 1, type=4 → apical_extent
    EXPECT_EQ(m.point_count, 3);
    EXPECT_FLOAT_EQ(m.total_extent, 30.0f);
    EXPECT_FLOAT_EQ(m.soma_extent, 0.0f);
    EXPECT_FLOAT_EQ(m.axon_extent, 0.0f);
    EXPECT_FLOAT_EQ(m.basal_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.apical_extent, 20.0f);
    EXPECT_FLOAT_EQ(m.custom_extent, 0.0f);
}

TEST(SwcParser, ComputeMetricsAllTypes) {
    const char* swc =
        "1 1 0 0 0 5 -1\n"
        "2 1 10 0 0 4 1\n"    // soma (type=1)
        "3 2 0 10 0 1 1\n"    // axon (type=2)
        "4 3 0 0 10 2 1\n"    // basal (type=3)
        "5 4 -10 0 0 2 1\n"   // apical (type=4)
        "6 5 0 -10 0 1 1\n";  // custom (type=5)
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    EXPECT_EQ(m.point_count, 6);
    EXPECT_FLOAT_EQ(m.soma_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.axon_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.basal_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.apical_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.custom_extent, 10.0f);
    EXPECT_FLOAT_EQ(m.total_extent, 50.0f);
}

// ═══════════════════════════════════════════════════════════════════
// Поиск точки по индексу
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, FindPoint) {
    const char* swc =
        "10 1 0 0 0 5 -1\n"
        "20 3 10 0 0 2 10\n";
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    const SwcPoint* p = m.find(10);
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->index, 10);
    EXPECT_FLOAT_EQ(p->radius, 5.0f);

    p = m.find(20);
    ASSERT_NE(p, nullptr);
    EXPECT_EQ(p->index, 20);

    // Несуществующий индекс
    p = m.find(999);
    EXPECT_EQ(p, nullptr);
}

// ═══════════════════════════════════════════════════════════════════
// Родитель не найден — точка не учитывается в метриках
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, OrphanPointHasNoExtent) {
    const char* swc =
        "1 1 0 0 0 5 -1\n"
        "2 3 10 0 0 2 99\n";  // родитель 99 не существует
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    // Точка 2 — сирота, не добавляет длины
    EXPECT_EQ(m.total_extent, 0.0f);
}

// ═══════════════════════════════════════════════════════════════════
// Цепочка из нескольких точек
// ═══════════════════════════════════════════════════════════════════
TEST(SwcParser, ChainExtent) {
    const char* swc =
        "1 1 0 0 0 5 -1\n"
        "2 3 3 4 0 2 1\n"    // dist=5 от 1 (3-4-5 треугольник)
        "3 3 6 8 0 1.5 2\n"; // dist=5 от 2
    std::string path = write_temp_swc(swc);
    SwcMorphology m = swc_parse(path.c_str());
    remove(path.c_str());

    EXPECT_EQ(m.point_count, 3);
    EXPECT_GT(m.total_extent, 0.0f);
    EXPECT_FLOAT_EQ(m.total_extent, 10.0f); // 5 + 5
}
