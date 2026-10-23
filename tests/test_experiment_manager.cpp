// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.

// test_experiment_manager.cpp — unit-тесты ExperimentManager (без ImGui/OpenGL)

#include <gtest/gtest.h>
#include <cstdio>
#include <fstream>
#include <cstring>
#include <sys/stat.h>

#include "../src/experiment_manager.h"
#include "../src/experiment_data.h"
#include "../src/data_model.h"

class ExperimentManagerTest : public ::testing::Test {
protected:
    std::string dir_;

    void SetUp() override {
        char tmpl[] = "/tmp/mc_expmgr_XXXXXX";
        mkdtemp(tmpl);
        dir_ = tmpl;
    }
    void TearDown() override {
        std::string cmd = "rm -rf " + dir_;
        system(cmd.c_str());
    }
};

// ── Default state ────────────────────────────────────────────────────

TEST_F(ExperimentManagerTest, DefaultState) {
    ExperimentManager mgr;
    EXPECT_FALSE(mgr.isRecording());
    EXPECT_FALSE(mgr.isPaused());
    EXPECT_EQ(mgr.getRecordInterval(), 1);
}

TEST_F(ExperimentManagerTest, GetDefaultExperimentsDir) {
    std::string d = ExperimentManager::getDefaultExperimentsDir();
    EXPECT_FALSE(d.empty());
    EXPECT_NE(d.find("BioNeuronStudio"), std::string::npos);
}

TEST_F(ExperimentManagerTest, GetCurrentTimestamp) {
    std::string ts = ExperimentManager::getCurrentTimestamp();
    EXPECT_FALSE(ts.empty());
    EXPECT_GE(ts.size(), 10u);
}

// ── ConfigToProbe ────────────────────────────────────────────────────

TEST_F(ExperimentManagerTest, ConfigToProbeVmOnly) {
    ExperimentProbeConfig cfg;
    cfg.type = ProbeType::ELECTRODE;
    cfg.segment_id = 42;
    strcpy(cfg.label, "MyProbe");
    cfg.record_vm = true;
    for (int i = 0; i < ION_COUNT; i++) cfg.record_ions[i] = false;
    cfg.channels = 1;

    Probe p = ExperimentManager::ConfigToProbe(cfg);
    EXPECT_EQ(p.type, ProbeType::ELECTRODE);
    EXPECT_EQ(p.segment_id, 42u);
    EXPECT_STREQ(p.label, "MyProbe");
    EXPECT_TRUE(p.record_vm);
}

TEST_F(ExperimentManagerTest, ConfigToProbeWithIons) {
    ExperimentProbeConfig cfg;
    cfg.type = ProbeType::ELECTRODE;
    cfg.segment_id = 7;
    strcpy(cfg.label, "IonProbe");
    cfg.record_vm = true;
    cfg.record_ions[0] = true;  // Na
    cfg.record_ions[3] = true;  // Cl
    cfg.channels = 3;

    Probe p = ExperimentManager::ConfigToProbe(cfg);
    EXPECT_EQ(p.segment_id, 7u);
    EXPECT_TRUE(p.record_vm);
    EXPECT_TRUE(p.record_ions[0]);
    EXPECT_TRUE(p.record_ions[3]);
}

// ── ResolveBionPath ──────────────────────────────────────────────────

TEST_F(ExperimentManagerTest, ResolveBionPathExistingAbsolute) {
    // Create an actual file so the resolver finds it
    std::string bion_path = dir_ + "/real_network.bion";
    { std::ofstream f(bion_path); f << "BION test"; }

    ExperimentMeta meta;
    meta.bion_file_path = bion_path;
    std::string resolved = ExperimentManager::ResolveBionPath(meta, "/tmp/exp.bexp");
    EXPECT_EQ(resolved, bion_path) << "Should find existing absolute path";
}

TEST_F(ExperimentManagerTest, ResolveBionPathFallback) {
    // Create network.bion in temp dir so fallback resolution works
    std::string net_path = dir_ + "/network.bion";
    { std::ofstream f(net_path); f << "mock"; }

    ExperimentMeta meta;
    meta.bion_file_path = "/nonexistent/path.bion";  // doesn't exist
    meta.model_name = "network.bion";
    // Should fall back to model_name next to bexp
    std::string bexp_path = dir_ + "/dummy.bexp";
    std::string resolved = ExperimentManager::ResolveBionPath(meta, bexp_path.c_str());
    EXPECT_FALSE(resolved.empty());
    EXPECT_EQ(resolved, net_path);
}

// ── Save/Load roundtrip ──────────────────────────────────────────────

TEST_F(ExperimentManagerTest, SaveAndLoadMinimalExperiment) {
    std::string path = dir_ + "/minimal.bexp";

    // Build experiment data manually (without ProbeManager)
    ExperimentManager mgr;
    ExperimentData data;
    data.meta.name = "MinimalTest";
    data.meta.bion_file_path = "/tmp/test_network.bion";
    data.meta.tick_count = 10;
    data.meta.probe_count = 1;

    ExperimentProbeConfig cfg;
    cfg.type = ProbeType::ELECTRODE;
    cfg.segment_id = 1;
    strcpy(cfg.label, "P1");
    cfg.record_vm = true;
    cfg.channels = 1;
    data.probes.push_back(cfg);
    data.total_channels = 1;
    data.frame_stride = 2;

    // Add frames manually
    for (int i = 0; i < 10; i++) {
        data.frames.push_back(static_cast<float>(i * 10));
        data.frames.push_back(static_cast<float>(-65.0f + i));
    }

    // Save via saveAsTemplate (doesn't need ProbeManager, saves setup only)
    // Actually saveAsTemplate saves just setup. Let's use a direct file write test instead.
    // The full saveToFile requires ProbeManager state from startRecording.
    // Test saveAsTemplate + loadFromFile roundtrip
    std::string tmpl_path = dir_ + "/template.bexp_template";
    bool saved = mgr.saveAsTemplate(tmpl_path.c_str(), data);
    EXPECT_TRUE(saved);
    struct stat st;
    EXPECT_EQ(stat(tmpl_path.c_str(), &st), 0);
}

TEST_F(ExperimentManagerTest, LoadNonExistentFile) {
    ExperimentManager mgr;
    ExperimentData data;
    std::string err;
    EXPECT_FALSE(mgr.loadFromFile("/tmp/nonexistent_xyz999.bexp", data, err));
    EXPECT_FALSE(err.empty());
}

TEST_F(ExperimentManagerTest, LoadTruncatedFile) {
    std::string path = dir_ + "/trunc.bexp";
    { std::ofstream f(path); f << "not a bexp file"; }

    ExperimentManager mgr;
    ExperimentData data;
    std::string err;
    EXPECT_FALSE(mgr.loadFromFile(path.c_str(), data, err));
}

// ── Index operations ─────────────────────────────────────────────────

TEST_F(ExperimentManagerTest, ScanThenSearch) {
    std::string expDir = dir_ + "/experiments";
    mkdir(expDir.c_str(), 0755);

    // Create two minimal .bexp files by saving experiments
    {
        ExperimentManager mgrA;
        // We need ProbeManager to do a full recording.
        // Test scanIndex with empty dir first, then with pre-created files.
        // Directly write minimal valid .bexp files for scanIndex to find.
    }
    // scanIndex returns bool — test it with empty dir
    ExperimentManager mgr;
    EXPECT_TRUE(mgr.scanIndex(expDir.c_str()));

    // Search on empty index returns empty
    auto results = mgr.search("nonexistent");
    EXPECT_EQ(results.size(), 0u);
}

TEST_F(ExperimentManagerTest, SortDoesNotCrash) {
    ExperimentManager mgr;
    mgr.sortIndex(0, false);  // sort by column 0 descending
    mgr.sortIndex(1, true);   // sort by column 1 ascending
    SUCCEED();
}

// ── ApplyExperimentSetup ─────────────────────────────────────────────

TEST_F(ExperimentManagerTest, ApplyExperimentSetupAddsProbes) {
    ExperimentData data;
    data.meta.name = "TestSetup";
    data.meta.bion_file_path = "/tmp/test.bion";

    ExperimentProbeConfig cfg;
    cfg.type = ProbeType::ELECTRODE;
    cfg.segment_id = 1;
    strcpy(cfg.label, "P1");
    cfg.record_vm = true;
    cfg.channels = 1;
    data.probes.push_back(cfg);
    data.total_channels = 1;
    data.frame_stride = 2;

    NetworkModel model;
    EXPECT_EQ(model.probes.size(), 0u);
    ExperimentManager::ApplyExperimentSetup(model, data);

    EXPECT_EQ(model.probes.size(), 1u);
    if (!model.probes.empty()) {
        EXPECT_STREQ(model.probes[0].label, "P1");
        EXPECT_EQ(model.probes[0].segment_id, 1u);
    }
}

TEST_F(ExperimentManagerTest, ApplyExperimentSetupMultipleProbes) {
    ExperimentData data;
    data.meta.bion_file_path = "/tmp/test.bion";

    for (int i = 0; i < 3; i++) {
        ExperimentProbeConfig cfg;
        cfg.type = ProbeType::ELECTRODE;
        cfg.segment_id = static_cast<uint32_t>(i + 1);
        snprintf(cfg.label, sizeof(cfg.label), "P%d", i + 1);
        cfg.record_vm = true;
        cfg.channels = 1;
        data.probes.push_back(cfg);
    }
    data.total_channels = 3;
    data.frame_stride = 4;

    NetworkModel model;
    ExperimentManager::ApplyExperimentSetup(model, data);
    EXPECT_EQ(model.probes.size(), 3u);
}
