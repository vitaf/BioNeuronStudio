// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#include <gtest/gtest.h>
#include "version_compare.h"

TEST(VersionCompare, ParseSemVer_Basic) {
    auto v = ParseSemVer("0.34.1");
    EXPECT_EQ(v.major, 0);
    EXPECT_EQ(v.minor, 34);
    EXPECT_EQ(v.patch, 1);
}

TEST(VersionCompare, ParseSemVer_OneDigit) {
    auto v = ParseSemVer("1.0.0");
    EXPECT_EQ(v.major, 1);
    EXPECT_EQ(v.minor, 0);
    EXPECT_EQ(v.patch, 0);
}

TEST(VersionCompare, ParseSemVer_Large) {
    auto v = ParseSemVer("99.99.99");
    EXPECT_EQ(v.major, 99);
    EXPECT_EQ(v.minor, 99);
    EXPECT_EQ(v.patch, 99);
}

TEST(VersionCompare, ParseSemVer_WithPreRelease) {
    auto v = ParseSemVer("0.35.0-beta1");
    EXPECT_EQ(v.major, 0);
    EXPECT_EQ(v.minor, 35);
    EXPECT_EQ(v.patch, 0);  // pre-release stripped, patch parsed
}

TEST(VersionCompare, ParseSemVer_WithPreReleaseDashOnly) {
    auto v = ParseSemVer("1.2.3-rc.2");
    EXPECT_EQ(v.major, 1);
    EXPECT_EQ(v.minor, 2);
    EXPECT_EQ(v.patch, 3);
}

TEST(VersionCompare, ParseSemVer_Null) {
    auto v = ParseSemVer(nullptr);
    EXPECT_EQ(v.major, 0);
    EXPECT_EQ(v.minor, 0);
    EXPECT_EQ(v.patch, 0);
}

TEST(VersionCompare, ParseSemVer_Empty) {
    auto v = ParseSemVer("");
    EXPECT_EQ(v.major, 0);
    EXPECT_EQ(v.minor, 0);
    EXPECT_EQ(v.patch, 0);
}

TEST(VersionCompare, ParseSemVer_Garbage) {
    auto v = ParseSemVer("not.a.version");
    EXPECT_EQ(v.major, 0);  // парсит цифры из мусора, но major должен быть корректен
}

TEST(VersionCompare, ParseSemVer_Partial) {
    auto v = ParseSemVer("0.16");
    EXPECT_EQ(v.major, 0);
    EXPECT_EQ(v.minor, 16);
    EXPECT_EQ(v.patch, 0);
}

TEST(VersionCompare, IsNewer_Major) {
    EXPECT_TRUE(IsNewer({1,0,0}, {0,99,99}));
    EXPECT_FALSE(IsNewer({0,99,99}, {1,0,0}));
}

TEST(VersionCompare, IsNewer_Minor) {
    EXPECT_TRUE(IsNewer({0,35,0}, {0,34,1}));
    EXPECT_FALSE(IsNewer({0,34,1}, {0,35,0}));
}

TEST(VersionCompare, IsNewer_Patch) {
    EXPECT_TRUE(IsNewer({0,34,2}, {0,34,1}));
    EXPECT_FALSE(IsNewer({0,34,0}, {0,34,1}));
}

TEST(VersionCompare, IsNewer_Equal) {
    EXPECT_FALSE(IsNewer({0,34,1}, {0,34,1}));
    EXPECT_FALSE(IsNewer({1,0,0}, {1,0,0}));
}

TEST(VersionCompare, IsNewer_Zero) {
    EXPECT_TRUE(IsNewer({0,0,1}, {0,0,0}));
    EXPECT_FALSE(IsNewer({0,0,0}, {0,0,0}));
}
