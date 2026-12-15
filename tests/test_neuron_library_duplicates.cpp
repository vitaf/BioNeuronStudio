// test_neuron_library_duplicates.cpp - regression test for inherited duplicate
// modifiers in NeuronLibrary blueprints.
//
// Derived blueprints (Pyramidal_L5_thin/L2_3/L6, MSN_D2) used to re-append the
// Ca2+/Cl- homeostasis block already inherited from their parent factory, and
// Thalamocortical / ThalamicRelay_MD appended the same soma channel twice.
// Every duplicate (compartment, ModifierType) pair is simulated as an extra
// channel population, and the 24-entry soma array silently dropped the child
// overrides that came after the duplicates (e.g. L2/3 KvDR 0.3).

#include <gtest/gtest.h>
#include "neuron_library.h"

#include <set>
#include <string>
#include <vector>

using namespace NeuronLibrary;

namespace {

struct NamedBlueprint {
    std::string name;
    NeuronBlueprint bp;
};

std::vector<NamedBlueprint> affectedBlueprints() {
    return {
        {"Pyramidal_L5_thick", Human::Pyramidal_L5_thick()},
        {"Pyramidal_L5_thin", Human::Pyramidal_L5_thin()},
        {"Pyramidal_L2_3", Human::Pyramidal_L2_3()},
        {"Pyramidal_L6", Human::Pyramidal_L6()},
        {"MSN_D1", Human::MSN_D1()},
        {"MSN_D2", Human::MSN_D2()},
        {"Thalamocortical", Human::Thalamocortical()},
        {"ThalamicRelay_MD", Human::ThalamicRelay_MD()},
    };
}

std::vector<int> duplicateSomaTypes(const NeuronBlueprint& bp) {
    std::set<int> seen;
    std::vector<int> dups;
    for (int i = 0; i < bp.soma_modifier_count; i++) {
        const int t = static_cast<int>(bp.soma_modifiers[i].type);
        if (!seen.insert(t).second) dups.push_back(t);
    }
    return dups;
}

std::vector<int> duplicateCompartmentTypes(const CompartmentBlueprint& c) {
    std::set<int> seen;
    std::vector<int> dups;
    for (int i = 0; i < c.modifier_count; i++) {
        const int t = static_cast<int>(c.modifiers[i].type);
        if (!seen.insert(t).second) dups.push_back(t);
    }
    return dups;
}

int somaCount(const NeuronBlueprint& bp, ModifierType t) {
    int n = 0;
    for (int i = 0; i < bp.soma_modifier_count; i++)
        if (bp.soma_modifiers[i].type == t) n++;
    return n;
}

float somaDensity(const NeuronBlueprint& bp, ModifierType t) {
    for (int i = 0; i < bp.soma_modifier_count; i++)
        if (bp.soma_modifiers[i].type == t) return bp.soma_modifiers[i].density;
    return -1.0f;
}

}  // namespace

TEST(NeuronLibraryDuplicates, NoDuplicateModifierPerCompartment) {
    for (const NamedBlueprint& nb : affectedBlueprints()) {
        const NeuronBlueprint& bp = nb.bp;
        for (int t : duplicateSomaTypes(bp))
            ADD_FAILURE() << nb.name << ": duplicate soma ModifierType " << t;
        for (int t : duplicateCompartmentTypes(bp.ais))
            ADD_FAILURE() << nb.name << ": duplicate AIS ModifierType " << t;
        for (int t : duplicateCompartmentTypes(bp.axon))
            ADD_FAILURE() << nb.name << ": duplicate axon ModifierType " << t;
        for (int d = 0; d < bp.dendrite_count; d++)
            for (int t : duplicateCompartmentTypes(bp.dendrites[d]))
                ADD_FAILURE() << nb.name << ": duplicate dendrites[" << d << "] ModifierType " << t;
    }
}

TEST(NeuronLibraryDuplicates, SomaArrayNotTruncated) {
    // 24 is the capacity of NeuronBlueprint::soma_modifiers; reaching it means
    // addSomaMod() may have silently dropped entries.
    for (const NamedBlueprint& nb : affectedBlueprints())
        EXPECT_LT(nb.bp.soma_modifier_count, 24) << nb.name;
}

TEST(NeuronLibraryDuplicates, HomeostasisBlockInheritedOnce) {
    const ModifierType block[] = {
        ModifierType::MOD_PMCA, ModifierType::MOD_NCX, ModifierType::MOD_KCC2,
        ModifierType::MOD_CA_LEAK, ModifierType::MOD_CA_BUFFER,
    };
    for (const NamedBlueprint& nb : affectedBlueprints())
        for (ModifierType t : block)
            EXPECT_EQ(somaCount(nb.bp, t), 1) << nb.name << " ModifierType " << static_cast<int>(t);

    // The derived pyramidal cells keep the parent's Ca2+ leak density.
    EXPECT_FLOAT_EQ(somaDensity(Human::Pyramidal_L5_thin(), ModifierType::MOD_CA_LEAK), 0.001f);
    EXPECT_FLOAT_EQ(somaDensity(Human::Pyramidal_L2_3(), ModifierType::MOD_CA_LEAK), 0.001f);
    EXPECT_FLOAT_EQ(somaDensity(Human::Pyramidal_L6(), ModifierType::MOD_CA_LEAK), 0.001f);
    EXPECT_FLOAT_EQ(somaDensity(Human::MSN_D2(), ModifierType::MOD_CA_LEAK), 0.001f);
}

TEST(NeuronLibraryDuplicates, ChildOverridesReplaceParentDensity) {
    const NeuronBlueprint l5 = Human::Pyramidal_L5_thick();
    const NeuronBlueprint l23 = Human::Pyramidal_L2_3();
    const NeuronBlueprint l6 = Human::Pyramidal_L6();

    // Parent densities are unchanged.
    EXPECT_FLOAT_EQ(somaDensity(l5, ModifierType::MOD_KV_DELAYED_RECTIFIER), 0.4f);
    EXPECT_FLOAT_EQ(somaDensity(l5, ModifierType::MOD_SK_CHANNEL), 0.2f);

    // Child overrides are applied in place, exactly once.
    EXPECT_EQ(somaCount(l23, ModifierType::MOD_KV_DELAYED_RECTIFIER), 1);
    EXPECT_FLOAT_EQ(somaDensity(l23, ModifierType::MOD_KV_DELAYED_RECTIFIER), 0.3f);
    EXPECT_EQ(somaCount(l6, ModifierType::MOD_SK_CHANNEL), 1);
    EXPECT_FLOAT_EQ(somaDensity(l6, ModifierType::MOD_SK_CHANNEL), 0.3f);
    EXPECT_EQ(somaCount(l6, ModifierType::MOD_KV_DELAYED_RECTIFIER), 1);
    EXPECT_FLOAT_EQ(somaDensity(l6, ModifierType::MOD_KV_DELAYED_RECTIFIER), 0.3f);
}

TEST(NeuronLibraryDuplicates, ThalamicSomaChannelsOnce) {
    const NeuronBlueprint tc = Human::Thalamocortical();
    EXPECT_EQ(somaCount(tc, ModifierType::MOD_HCN2), 1);
    EXPECT_FLOAT_EQ(somaDensity(tc, ModifierType::MOD_HCN2), 0.3f);

    const NeuronBlueprint md = Human::ThalamicRelay_MD();
    EXPECT_EQ(somaCount(md, ModifierType::MOD_PIR_TTYPE_CALCIUM), 1);
    EXPECT_FLOAT_EQ(somaDensity(md, ModifierType::MOD_PIR_TTYPE_CALCIUM), 0.5f);
}
