#!/usr/bin/env python3
# -*- coding: utf-8 -*-
# Массовый проход: морфология дендритов (ветвление/taper) по морфологическим классам.
# Вставляет branch_order/bifurcation_ratio/taper_ratio/taper_form после каждой строки
# `b.dendrites[i].type=SegmentType::DENDRITE;` в neuron_library.h, если ещё не вставлено.
# Каждое значение — с источником в комментарии (DENDRITE_MORPHOLOGY.md).

import re, sys

PATH = "src/neuron_library.h"

# Класс -> (поля, комментарий-источник). bifurcation_ratio опущен = дефолт Rall 3/2 (0.63).
CLASS = {
    "pyramidal":  ("branch_order=2; taper_ratio=0.5f; taper_form=GradientForm::EXPONENTIAL;",
                   "пирамидный: эксп. taper (Turner & Schwartzkroin), human (Eyal 2016/Mertens 2024)"),
    "interneuron":("branch_order=1; bifurcation_ratio=0.707f; taper_ratio=0.8f;",
                   "интернейрон: area-conserving 0.707 (EM serial, НЕ Rall 3/2)"),
    "purkinje":   ("branch_order=2; bifurcation_ratio=0.79f; taper_ratio=0.78f;",
                   "Пуркинье: ствол 4.1->терминал 1.0 мкм (vertex analysis, крыса)"),
    "granule":    ("branch_order=1; taper_ratio=0.7f;",
                   "гранулярный: 3/2 дистально (dentate granule)"),
    "motor":      ("branch_order=2; taper_ratio=0.88f;",
                   "мотонейрон: 12% диаметра/ветвь (Kernell & Zwaagstra 1989)"),
    "stellate":   ("branch_order=1; taper_ratio=0.8f;",
                   "звёздчатый (нужна лит. точного taper)"),
    "thalamic":   ("branch_order=1; taper_ratio=0.8f;",
                   "таламический (нужна лит. точного taper)"),
    "msn":        ("branch_order=1; taper_ratio=0.7f;",
                   "MSN стриатум (нужна лит. точного taper)"),
    "retinal":    ("branch_order=1; taper_ratio=0.8f;",
                   "ретинальный (нужна лит. точного taper)"),
    "default":    ("branch_order=1; taper_ratio=0.8f;",
                   "общий принцип ветвления дендритов (нужна лит. точного значения)"),
    "skip":       (None, None),  # глия / псевдоуниполярные / нет дендритов
}

# имя -> класс
NAME = {
    # Головастиковые
    "RB": "skip", "PINEAL": "skip", "GLIA_RADIAL": "skip", "KolmerAgduhr": "skip",
    "EpendymalCell": "skip", "SkinTouch": "skip", "OTOLITH": "skip", "SEMICIRCULAR": "skip",
    "AUDITORY_SENSOR": "skip", "ELECTRORECEPTOR": "skip", "MAGNETORECEPTOR": "skip",
    "ORN": "skip", "TRIGEMINAL": "skip", "PROPRIOCEPTOR": "skip",
    "dIN": "interneuron", "cIN": "interneuron", "aIN": "interneuron", "dlc_MHR": "interneuron",
    "DS_IN": "interneuron", "RESP_CPG": "interneuron",
    "mn": "motor",
    "HYPOTHALAMIC": "default", "TECTUM": "default", "TECTUM_GABA": "default",
    "LL": "default", "SER": "default", "AVOID": "default", "RAPHE": "default",
    "DA_NEURON": "default", "LC_NEURON": "default", "OLF_BULB": "default",
    # Кора
    "Pyramidal_L5_thick": "pyramidal", "Pyramidal_L5_thin": "pyramidal",
    "Pyramidal_L2_3": "pyramidal", "Pyramidal_L6": "pyramidal", "Betz_L5": "pyramidal",
    "vonEconomo": "pyramidal",
    "Basket_PV": "interneuron", "Martinotti_SST": "interneuron", "Chandelier": "interneuron",
    "DoubleBouquet_VIP": "interneuron", "Neurogliaform": "interneuron", "Bitufted": "interneuron",
    "Bipolar_VIP": "interneuron", "CajalRetzius": "interneuron",
    "SpinyStellate_L4": "stellate",
    # Гиппокамп
    "CA1_Pyramidal": "pyramidal", "CA3_Pyramidal": "pyramidal", "CA2_Pyramidal": "pyramidal",
    "Subiculum_Pyramidal": "pyramidal", "Mossy_Hilus": "pyramidal",
    "DentateGranule": "granule",
    "OLM_SST": "interneuron", "Bistratified": "interneuron",
    "Stellate_EC_LII": "stellate",
    # Мозжечок
    "Purkinje": "purkinje", "Granule_cerebellum": "granule", "UnipolarBrush": "granule",
    "Golgi_cerebellum": "interneuron", "Stellate_Cerebellum": "stellate",
    "Basket_Cerebellum": "interneuron", "Lugaro": "interneuron",
    "DentateNucleus": "default", "InterpositusNucleus": "default", "FastigialNucleus": "default",
    # Базальные ганглии / стриатум
    "MSN_D1": "msn", "MSN_D2": "msn", "MSN_D1D2": "msn",
    "Cholinergic_TAN": "interneuron", "FS_Striatal": "interneuron", "LTS_Striatal": "interneuron",
    "Calretinin_Striatal": "interneuron",
    "SubthalamicNucleus": "default", "GPe": "default", "GPi": "default",
    # Таламус
    "Thalamocortical": "thalamic", "ThalamicReticular": "thalamic",
    "ThalamicRelay_LGN": "thalamic", "ThalamicRelay_MGN": "thalamic", "ThalamicRelay_VPL": "thalamic",
    "ThalamicRelay_Pulvinar": "thalamic", "ThalamicRelay_MD": "thalamic",
    "ThalamicInterneuron": "interneuron",
    # Мотонейроны
    "AlphaMotorNeuron": "motor", "GammaMotorNeuron": "motor",
    "Oculomotor_MN": "motor", "Trochlear_MN": "motor", "Abducens_MN": "motor",
    "Facial_MN": "motor", "VagusMotor_MN": "motor", "Accessory_MN": "motor",
    "Hypoglossal_MN": "motor", "Phrenic_MN": "motor", "TrigeminalMotor_MN": "motor",
    # Спинальные интернейроны
    "Renshaw": "interneuron", "Ia_Inhibitory": "interneuron", "Commissural_IN_Spinal": "interneuron",
    "V0_Interneuron": "interneuron", "V0v_Interneuron": "interneuron", "V0c_Interneuron": "interneuron",
    "V1_Interneuron": "interneuron", "V2a_Interneuron": "interneuron", "V2b_Interneuron": "interneuron",
    "V3_Interneuron": "interneuron",
    # Сенсорные псевдоуниполярные
    "C_Fiber_Nociceptor": "skip", "A_Delta_Nociceptor": "skip", "SpiralGanglion": "skip",
    "TrigeminalMesencephalic": "skip", "TRPM8_ColdSensor": "skip", "TRPV3_WarmSensor": "skip",
    "Itch_C_Fiber": "skip", "TRPA1_Nociceptor": "skip", "Proprioceptive_Sensory": "skip",
    # Ретина
    "RetinalGanglion_M": "retinal", "RetinalGanglion_Mtype": "retinal",
    "RetinalGanglion_Bistratified": "retinal", "ipRGC": "retinal",
    "RetinalBipolar_ON": "retinal", "RetinalBipolar_OFF": "retinal", "RodBipolarCell": "retinal",
    "RetinalAmacrine_AII": "retinal", "StarburstAmacrine": "retinal",
    "Amacrine_Dopaminergic": "retinal", "Amacrine_A17": "retinal", "Amacrine_Glycinergic": "retinal",
    "RetinalHorizontal": "retinal",
    "ConePhotoreceptor": "skip", "RodPhotoreceptor": "skip", "RetinalPigmentEpithelium": "skip",
    # Обоняние
    "OlfactoryReceptorNeuron_Human": "skip",
    "Mitral": "pyramidal", "Tufted": "pyramidal",
    "Periglomerular": "interneuron", "OlfactoryGranule": "granule",
    # Миндалина
    "Amygdala_Pyramidal": "pyramidal", "Amygdala_Stellate": "stellate", "ITC_Amygdala": "interneuron",
    # Глия
    "Astrocyte_Protoplasmic": "skip", "Astrocyte_Fibrous": "skip", "Oligodendrocyte": "skip",
    "Microglia": "skip", "NG2_Polydendrocyte": "skip", "Bergmann_Glia": "skip",
    "SchwannCell": "skip", "SatelliteGlia_DRG": "skip", "EntericGlia": "skip", "Pericyte": "skip",
    "ChoroidPlexusEpithelium": "skip", "MeningealCell": "skip", "OlfactoryEnsheathingGlia": "skip",
    "EndothelialCell_CNS": "skip", "VascularSmoothMuscle_CNS": "skip",
    "AreaPostrema": "skip", "SubfornicalOrgan": "skip", "OVLT": "skip",
    # Волосковые клетки / не-нейроны
    "InnerHairCell": "skip", "OuterHairCell": "skip",
    "VestibularHairCell_TypeI": "skip", "VestibularHairCell_TypeII": "skip",
    "TasteReceptorCell": "skip", "CarotidBody_Glomus": "skip", "Pinealocyte": "skip",
    "Tanycyte": "skip", "PancreaticBetaCell": "skip", "PancreaticAlphaCell": "skip",
    "EnterochromaffinCell": "skip", "Corticotroph": "skip", "Gonadotroph": "skip",
    "Thyrotroph": "skip", "Somatotroph": "skip", "Lactotroph": "skip",
}

# Всё, что не в NAME, — default (нужна лит.).
DEFAULT_CLASS = "default"

def class_of(name):
    return NAME.get(name, DEFAULT_CLASS)

def main():
    with open(PATH, encoding="utf-8") as f:
        lines = f.readlines()

    cur_name = None
    out = []
    inserted = 0
    skipped = 0
    for i, line in enumerate(lines):
        m = re.match(r'inline NeuronBlueprint ([A-Za-z0-9_]+)\(\)', line)
        if m:
            cur_name = m.group(1)
        out.append(line)
        # ищем строку конфигурации дендрита (type= может быть НЕ первым полем)
        dm = re.search(r'b\.dendrites\[(\d+)\]\.type=SegmentType::DENDRITE', line)
        if dm and cur_name is not None:
            cls = class_of(cur_name)
            fields, comment = CLASS[cls]
            if fields is None:
                skipped += 1
                continue
            # проверяем, что следующая строка ещё не вставлена
            nxt = lines[i+1] if i+1 < len(lines) else ""
            if "branch_order=" in nxt:
                continue
            indent = re.match(r'\s*', line).group(0)
            idx = dm.group(1)
            fld = fields.replace("branch_order=", f"b.dendrites[{idx}].branch_order=") \
                        .replace("taper_ratio=", f"b.dendrites[{idx}].taper_ratio=") \
                        .replace("bifurcation_ratio=", f"b.dendrites[{idx}].bifurcation_ratio=") \
                        .replace("taper_form=", f"b.dendrites[{idx}].taper_form=")
            out.append(f"{indent}{fld}  // {comment}\n")
            inserted += 1

    with open(PATH, "w", encoding="utf-8") as f:
        f.writelines(out)

    print(f"inserted={inserted} skipped={skipped}")

if __name__ == "__main__":
    main()
