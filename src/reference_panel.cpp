// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// reference_panel.cpp — справочник модификаторов (124) и генов (46).
// Вкладки: «Модификаторы» / «Гены». Каждая с обзором (категории+поиск) и карточкой.
#include "reference_panel.h"
#include <imgui.h>
#include <cstring>
#include <cstdio>
#include <cctype>

// ═══════════════════════════════════════════════════════════════════
// МОДИФИКАТОРЫ — категории
// ═══════════════════════════════════════════════════════════════════
static const ReferencePanel::CategoryGroup kModCategories[] = {
    {"Базовые",                   0,   7},
    {"Ионотропные рецепторы",     8,  16},
    {"Метаботропные Gi/o",       17,  40},
    {"Метаботропные Gs",         41,  51},
    {"Метаботропные Gq/11",      52,  62},
    {"Neuroblox",                63,  76},
    {"Соматические",             77,  79},
    {"Generic (параметрические)", 80,  81},
    {"STDP / Пластичность",      82,  86},
    {"Консолидация памяти",      87,  92},
    {"Сенсоры / CPG",            93,  97},
    {"Ca²⁺/K⁺/Cl⁻ гомеостаз",   98, 102},
    {"Каналы ритмогенеза",      103, 123},
    {"Ca²⁺/внутриклет. каскады", 124, 139},
    {"Аксон/сенсоры/транспорт",  140, 149},
    {"K⁺/Na⁺/TRP-каналы",        150, 196},
    {"Прочие каналы (197-211)",  197, 212},
};
static constexpr int kModCategoryCount = sizeof(kModCategories) / sizeof(kModCategories[0]);

// ═══════════════════════════════════════════════════════════════════
// ГЕНЫ — таблица описаний (46) и категории
// ═══════════════════════════════════════════════════════════════════
static const ReferencePanel::GeneDesc kGenes[57] = {
    // 0-3: Immediate Early Genes / транскрипционные факторы
    {"CREB",   "CREB (cAMP Response Element Binding)",    "Факторы транскрипции (IEG)",
     "Центральный транскрипционный фактор пластичности. Активируется PKA (cAMP), CaMKII, ERK (pCREB). "
     "Связывает CRE-элементы промоторов, запускает экспрессию c-Fos, BDNF, Arc. "
     "Ключевой узел консолидации LTP→структурная пластичность. pCREB в 2-5× выше при LTP."},
    {"c-Fos",  "c-Fos (FBJ Murine Osteosarcoma Viral Oncogene Homolog)", "Факторы транскрипции (IEG)",
     "Немедленный ранний ген (IEG), активируется в течение 5-15 мин после индукции LTP/LTD. "
     "Гетеродимер c-Fos/c-Jun = AP-1 транскрипционный комплекс. "
     "Маркер нейрональной активации: экспрессия ↑ при обучении, судорогах, стрессе. Период полураспада мРНК ~30 мин."},
    {"Zif268", "Zif268 (EGR1 — Early Growth Response 1)", "Факторы транскрипции (IEG)",
     "Цинк-пальцевый транскрипционный фактор. Активируется MAPK/ERK через 15-30 мин. "
     "Регулирует экспрессию Synapsin I/II, GluR1, PSD-95. Необходим для поздней LTP и консолидации памяти. "
     "Экспрессия зависит от NMDA-активации. Критичен для реконсолидации (лабилизация→Zif268↑→рестабилизация)."},
    {"Arc",    "Arc (Activity-Regulated Cytoskeleton-Associated Protein)", "Факторы транскрипции (IEG)",
     "IEG, мРНК транспортируется в дендриты и транслируется локально в активированных шипиках. "
     "Связывает эндоцитозный аппарат (Dynamin, Endophilin) → усиливает AMPAR-эндоцитоз → LTD-подобное ослабление. "
     "Обратная связь: активация синапса→Arc↑→AMPAR↓ → гомеостатическое масштабирование."},

    // 4-7: Факторы роста и пластичности
    {"BDNF",   "BDNF (Brain-Derived Neurotrophic Factor)", "Факторы роста и пластичности",
     "Нейротрофин, синтезируется как pro-BDNF→tPA→зрелый BDNF. Активирует TrkB→PI3K/AKT, MAPK/ERK, PLCγ. "
     "Критичен для LTP (особенно поздней фазы): BDNF↑→mTORC1↑→белковый синтез. Pro-BDNF→p75NTR→LTD. "
     "Val66Met полиморфизм → нарушение трафика BDNF → риск психиатрических заболеваний."},
    {"Cofilin","Cofilin-1 (CFL1)", "Факторы роста и пластичности",
     "Актин-деполимеризующий фактор. Разбирает F-актин→G-актин, обеспечивая динамику цитоскелета шипиков. "
     "Регуляция: фосфорилирование LIMK→p-Cofilin (неактивен); дефосфорилирование Slingshot/Chronophin→активен. "
     "При LTP: Cofilin↓ (стабилизация актина). При LTD: Calcineurin→Cofilin↑ (сжатие шипика)."},
    {"MMP-9",  "MMP-9 (Matrix Metalloproteinase-9, Gelatinase B)", "Факторы роста и пластичности",
     "Внеклеточная протеаза, расщепляет ламинин, фибронектин, интегриновые лиганды. "
     "Секретируется в ответ на синаптическую активацию (NMDA→ERK→AP-1→MMP-9). "
     "Расщепляет β-дистрогликан→ICAM-5→облегчает интеграцию AMPAR в PSD. "
     "Необходима для структурной пластичности и поздней LTP. Чрезмерная активность → эпилептогенез."},
    {"TIMP",   "TIMP-1/2 (Tissue Inhibitor of Metalloproteinases)", "Факторы роста и пластичности",
     "Эндогенные ингибиторы MMP. TIMP-1 ингибирует MMP-9, TIMP-2 — MMP-2. "
     "Баланс MMP/TIMP регулирует ремоделирование внеклеточного матрикса. "
     "TIMP↑→стабилизация ECM→ограничение пластичности. TIMP↓→MMP активность↑→структурная пластичность."},

    // 8-9: Глутаматные рецепторы
    {"GluR1",  "GluR1 (GRIA1 — AMPA Receptor Subunit 1)", "Глутаматные рецепторы",
     "Субъединица AMPA-рецептора. GluR1/GluR2 гетеромеры — основные AMPAR синапса. "
     "GluR1-содержащие AMPAR встраиваются в синапс при LTP (CaMKII-зависимый trafficking). "
     "Внесинаптические резервные пулы. C-терминальный домен связывает SAP97, 4.1N."},
    {"GluR2",  "GluR2 (GRIA2 — AMPA Receptor Subunit 2)", "Глутаматные рецепторы",
     "Субъединица AMPA-рецептора. Q/R-редактирование → Ca²⁺-непроницаемость (GluR2-содержащие AMPAR). "
     "GluR2-недостаточность → Ca²⁺-проницаемые AMPAR → excitotoxicity (амиотрофический латеральный склероз, ишемия). "
     "Регуляция trafficking: NSF, PICK1, GRIP1/ABP."},

    // 10-15: Скаффолд и адгезия
    {"PSD-95", "PSD-95 (DLG4 — Postsynaptic Density 95)", "Скаффолд и адгезия",
     "Главный скаффолд-белок глутаматергических синапсов. PDZ-домены связывают GluN2B (NMDA), Stargazin (AMPAR), "
     "Neuroligin, SynGAP. GK-домен связывает AKAP79/150→PKA+Calcineurin. "
     "Кластеризует рецепторы в PSD. PSD-95↑→размер шипика↑, AMPAR-ответ↑. Плотность ~300 молекул/PSD."},
    {"Neurexin","Neurexin (NRXN1-3)", "Скаффолд и адгезия",
     "Пресинаптический трансмембранный белок (>2000 изоформ через альтернативный сплайсинг). "
     "Взаимодействует транс-синаптически с Neuroligin, LRRTM, Calsyntenin, Latrophilin. "
     "NRXN-NLGN комплекс → организация пре-/постсинаптической специализации. "
     "Делеции NRXN1 → шизофрения, аутизм. α-Neurexin: EGF+ламинин-подобный; β-Neurexin: короткий."},
    {"Neuroligin","Neuroligin (NLGN1-4)", "Скаффолд и адгезия",
     "Постсинаптический трансмембранный белок, лиганд Neurexin. NLGN1 — глутаматергические, NLGN2 — GABA-ергические. "
     "Связывает PSD-95 через C-терминальный PDZ-лиганд → кластеризация рецепторов. "
     "Мутации NLGN3/4 → аутизм (R451C, D396X). Внеклеточный домен: холинэстераза-подобный."},
    {"Dynamin","Dynamin-1 (DNM1)", "Эндоцитоз",
     "ГТФаза, обеспечивает отпочковывание везикул от мембраны (clathrin-mediated endocytosis). "
     "Критична для рециклирования синаптических везикул и AMPAR-эндоцитоза. "
     "Dynamin-спираль сжимает шейку везикулы при GTP гидролизе. Dynasore — ингибитор. "
     "DNM1 мутации → эпилептическая энцефалопатия."},
    {"Clathrin","Clathrin (CLTC — Clathrin Heavy Chain)", "Эндоцитоз",
     "Трискелетная (triskelion) структура: 3×Clathrin Heavy Chain + 3×Light Chain. "
     "Полимеризуется в гексагональную решётку на цитоплазматической стороне мембраны → окаймлённые ямки. "
     "Адаптерный комплекс AP-2 связывает карго (AMPAR, рецепторы) с Clathrin. "
     "Ключевой компонент AMPAR-эндоцитоза при LTD и конститутивного рециклирования."},

    // 16-19: Сигнальные пути
    {"IntegrinB3","Integrin β3 (ITGB3)", "Адгезия и сигналинг",
     "Трансмембранный рецептор внеклеточного матрикса. Гетеродимер αVβ3 — основной интегрин синапсов. "
     "Связывает RGD-последовательности (фибронектин, витронектин, ламинин). "
     "Активирует FAK→Src→ERK при механическом напряжении. Регулирует стабилизацию LTP (3-5 мин задержка). "
     "β3-KO → нарушение поздней LTP, но не ранней."},
    {"TrkB",   "TrkB (NTRK2 — Tropomyosin-Related Kinase B)", "Адгезия и сигналинг",
     "Рецепторная тирозинкиназа для BDNF/NT-4. Димеризуется при связывании BDNF→аутофосфорилирование Y515/Y816. "
     "Y515→Shc→Ras→MAPK/ERK (дифференцировка). Y816→PLCγ1→PKC+Ca²⁺ (пластичность). "
     "Также PI3K→AKT→mTORC1 (белковый синтез). TrkB-FL (полноразмерный) и TrkB-T1 (усечённый, доминантно-негативный)."},
    {"mTOR",   "mTOR (MTOR — Mechanistic Target of Rapamycin)", "Сигнальные пути (TrkB/mTOR)",
     "Серин/треонин-киназа, каталитическая субъединица mTORC1. Интегрирует сигналы: "
     "BDNF/TrkB→PI3K→AKT→mTORC1; аминокислоты (leucine)→RAG→mTORC1; энергия ATP↓→AMPK⊣mTORC1. "
     "Фосфорилирует S6K1 и 4E-BP → инициация трансляции → синтез пластических белков. "
     "Рапамицин — селективный ингибитор. mTORC1↑ критичен для поздней L-LTP."},
    {"S6K1",   "S6K1 (RPS6KB1 — p70 S6 Kinase 1)", "Сигнальные пути (TrkB/mTOR)",
     "Киназа, фосфорилируемая mTORC1 (Thr389). Фосфорилирует рибосомальный белок S6→трансляция 5'TOP мРНК. "
     "Участвует в синтезе рибосомальных белков и факторов трансляции. "
     "S6K1-KO → уменьшение размера клеток, нарушение L-LTP. Маркер mTORC1-активности."},
    {"4E-BP",  "4E-BP1 (EIF4EBP1 — eIF4E-Binding Protein 1)", "Сигнальные пути (TrkB/mTOR)",
     "Ингибитор инициации трансляции. Гипофосфорилированный 4E-BP связывает eIF4E→подавляет кэп-зависимую трансляцию. "
     "mTORC1 фосфорилирует 4E-BP→диссоциация от eIF4E→инициация трансляции. "
     "Ключевой регулятор синтеза пластических белков (GluR1, PSD-95, CaMKII). 4E-BP2 — нейрональная изоформа."},

    // 20-25: Факторы транскрипции развития
    {"LHX3",   "LHX3 (LIM Homeobox 3)", "Факторы транскрипции развития",
     "LIM-гомеодоменный транскрипционный фактор. Определяет судьбу моторных нейронов (MN) и интернейронов V2. "
     "Кооперирует с ISLET1, NLI. Спецификация MN: LHX3+ISLET1→MN; LHX3 только→V2-интернейроны. "
     "Регуляция в спинном мозге: градиент Shh (ventral), BMP (dorsal)."},
    {"ISLET1", "ISLET1 (ISL1 — ISL LIM Homeobox 1)", "Факторы транскрипции развития",
     "LIM-гомеодоменный транскрипционный фактор. Ключевой маркер постмитотических моторных нейронов. "
     "Кооперирует с LHX3 через NLI-димеризацию → MN-специфическая генная программа (ChAT, Hb9). "
     "Также экспрессируется в островковых клетках поджелудочной железы, кардиомиоцитах."},
    {"PAX2",   "PAX2 (Paired Box 2)", "Факторы транскрипции развития",
     "Парный бокс-транскрипционный фактор. Определяет GABA-ергическую судьбу в вентральном спинном мозге. "
     "Взаимодействует с PTF1A. PAX2⁺ предшественники→dI4, dI6, V0, V1 ингибиторные интернейроны. "
     "Экспрессия индуцируется BMP сигналингом (дорсально). Противопоставлен MNX1 (моторная программа)."},
    {"BRN3A",  "BRN3A (POU4F1 — POU Class 4 Homeobox 1)", "Факторы транскрипции развития",
     "POU-доменный транскрипционный фактор. Ключевой для дифференцировки и выживания сенсорных нейронов. "
     "TrkA⁺ ноцицепторы, TrkB⁺ механорецепторы, TrkC⁺ проприоцепторы. "
     "Регулирует экспрессию TRPV1, Nav1.7-1.9. BRN3A-KO → потеря сенсорных нейронов."},
    {"MNX1",   "MNX1 (HB9 — Motor Neuron and Pancreas Homeobox 1)", "Факторы транскрипции развития",
     "Гомеодоменный транскрипционный фактор. Постмитотический селектор моторных нейронов. "
     "MNX1⁺ MN → выход аксонов в вентральный корешок. Кооперирует с ISLET1/LHX3 → ChAT, VAChT экспрессия. "
     "Репрессирует V2-интернейронную программу. MNX1 мутации → синдром Куррарино."},
    {"LMX1B",  "LMX1B (LIM Homeobox Transcription Factor 1 Beta)", "Факторы транскрипции развития",
     "LIM-гомеодоменный транскрипционный фактор. Дорсальная спецификация: LMX1B⁺→dI5 (серотонинергические?). "
     "Критичен для дофаминергических нейронов среднего мозга (mDA): LMX1B→PITX3→NURR1→TH (тирозингидроксилаза). "
     "Мутации → Nail-Patella синдром (скелетные аномалии, глаукома)."},

    // 26-36: Ионные каналы (гены)
    {"Nav1.1", "Nav1.1 (SCN1A — Sodium Voltage-Gated Channel α Subunit 1)", "Ионные каналы",
     "Потенциал-зависимый Na⁺ канал. Основной Na⁺ канал тормозных интернейронов (PV⁺, SOM⁺). "
     "Быстрая активация/инактивация → генерация потенциала действия. "
     "SCN1A мутации: GEFS+ (генерализованная эпилепсия с фебрильными судорогами), синдром Драве. "
     "Снижение функции → гиповозбудимость интернейронов → сеть гиперактивна."},
    {"Kv4.2",  "Kv4.2 (KCND2 — Potassium Voltage-Gated Channel Subfamily D Member 2)", "Ионные каналы",
     "A-type K⁺ канал (I_A). Быстрая активация + быстрая инактивация. Обеспечивает back-propagation damping в дендритах. "
     "Регуляция: CaMKII-фосфорилирование → сдвиг инактивации вправо → увеличение дендритной возбудимости при LTP. "
     "ERK-фосфорилирование → снижение проводимости. Градиент плотности: сома < проксимальные дендриты < дистальные."},
    {"Kv7.2",  "Kv7.2 (KCNQ2 — Potassium Voltage-Gated Channel Subfamily Q Member 2)", "Ионные каналы",
     "Медленный K⁺ канал, компонент M-тока (с Kv7.3). Активируется ниже порога спайка (−60mV), медленная кинетика. "
     "Подавляется Gq/11→PLCβ→PIP2 depletion (мускариновая супрессия). "
     "KCNQ2 мутации → BFNE (доброкачественные семейные неонатальные судороги). Ретигабин — активатор Kv7."},
    {"Kv7.3",  "Kv7.3 (KCNQ3 — Potassium Voltage-Gated Channel Subfamily Q Member 3)", "Ионные каналы",
     "Медленный K⁺ канал, гетеротетрамер с Kv7.2 формирует нативный M-ток. "
     "Kv7.3 повышает поверхностную экспрессию Kv7.2. Гомомеры Kv7.3 — слабый ток, требуется Kv7.2. "
     "KCNQ3 мутации → BFNE, аутизм. Экспрессия: широко в ЦНС (кора, гиппокамп, таламус)."},
    {"Cav3.1", "Cav3.1 (CACNA1G — Calcium Voltage-Gated Channel Subunit α1G)", "Ионные каналы",
     "T-type Ca²⁺ канал (низкопороговый, LVA). Активация −70..−60mV, быстрая инактивация (~20ms). "
     "Деинактивация при гиперполяризации <−75mV — ключевой механизм PIR. "
     "Обеспечивает ритмическую активность (таламус, CPG). Участвует в rebound-спайках dIN. "
     "Каналопатии: абсансная эпилепсия (CACNA1G gain-of-function)."},
    {"HCN1",   "HCN1 (Hyperpolarization-Activated Cyclic Nucleotide-Gated Channel 1)", "Ионные каналы",
     "HCN-канал (I_h/pacing current). Активируется гиперполяризацией <−60mV, проводит Na⁺/K⁺ (E_rev≈−30mV). "
     "Быстрая кинетика (tau~30-60ms). Модуляция cAMP: сдвиг активации вправо на +5-15mV → ускорение. "
     "Обеспечивает пейсмекерную активность, резонанс, PIR-деполяризацию. Градиент экспрессии: дистальные дендриты > сома."},
    {"HCN2",   "HCN2 (Hyperpolarization-Activated Cyclic Nucleotide-Gated Channel 2)", "Ионные каналы",
     "HCN-канал, медленная кинетика (tau~200-500ms). Высокая cAMP-чувствительность (сдвиг до +15mV). "
     "HCN1+HCN2 гетеромеры — основной нейрональный I_h. Критичен для ритмогенеза (CPG головастика, таламус, сердце). "
     "HCN2-KO → отсутствие I_h в таламусе, нарушение сна, снижение болевой чувствительности."},
    {"Kir2.1", "Kir2.1 (KCNJ2 — Potassium Inwardly Rectifying Channel 2)", "Ионные каналы",
     "Inward-rectifier K⁺ канал. Проводит K⁺ входящий при V_m<E_K, выходящий ограничен полиаминами/Mg²⁺. "
     "Устанавливает потенциал покоя (V_rest ~ −70mV). PIP2-зависимый: PIP2 depletion→Kir2.1 закрыт. "
     "Экспрессия: глия, скелетные мышцы, сердце, нейроны. KCNJ2 мутации → синдром Андерсена-Тавила."},
    {"TREK-1", "TREK-1 (KCNK2 — Potassium Two-Pore Domain Channel Subfamily K Member 2)", "Ионные каналы",
     "Двухпоровый K⁺ канал утечки (K2P). Фоновый K⁺ ток, не потенциал-зависимый. "
     "Механочувствительный (растяжение мембраны → открытие), термочувствительный (нагрев→открытие). "
     "Модуляция: GPCR (Gq→ингибирование, Gs→активация), pH (кислый→открытие), PUFA (арахидоновая к-та→открытие). "
     "Анестетики (галотан, изофлюран) активируют TREK-1. Ключевой регулятор возбудимости."},
    {"BK",     "BK (KCNMA1 — Potassium Calcium-Activated Channel, Big K)", "Ионные каналы",
     "Кальций-активируемый K⁺ канал большой проводимости (~250pS). Активация: Ca²⁺ + деполяризация. "
     "Спайковая реполяризация: BK→быстрый AHP (fAHP, 1-5ms). Локализация: пресинаптические терминали → "
     "Ca²⁺-зависимое укорочение спайка → ограничение Ca²⁺ входа. Мутации → эпилепсия, дискинезии, гипертензия."},
    {"KNa",    "KNa (KCNT1 — Sodium-Activated Potassium Channel)", "Ионные каналы",
     "Na⁺-активируемый K⁺ канал (Slack). Активируется Na⁺ (EC₅₀~40mM), не Ca²⁺. "
     "Обеспечивает медленный AHP (sAHP, 100ms-2s). Связывает Na⁺ нагрузку при пачке спайков → длительная гиперполяризация. "
     "Взаимодействует с Fragile-X белок FMRP. KCNT1 мутации → MMFSI (злокачественные мигрирующие парциальные судороги младенчества)."},

    // 37-45: Синаптический выброс
    {"Synapsin","Synapsin I (SYN1)", "Синаптический выброс",
     "Ассоциированный с синаптическими везикулами фосфопротеин. Связывает везикулы с актиновым цитоскелетом → резервный пул. "
     "Фосфорилирование CaMKII/PKA (Ser9, Ser566, Ser603) → диссоциация → мобилизация везикул в ready-releasable пул. "
     "Synapsin-KO → истощение резервного пула, усиленное синаптическое утомление."},
    {"VAMP2",  "VAMP2 (Vesicle-Associated Membrane Protein 2, Synaptobrevin-2)", "Синаптический выброс",
     "v-SNARE-белок синаптических везикул. Образует SNARE-комплекс: VAMP2+Syntaxin-1A+SNAP-25 → сближение мембран. "
     "Мишень ботулинических токсинов (BoNT/B, BoNT/D, BoNT/F, BoNT/G) и столбнячного токсина (TeNT). "
     "Ключевой компонент Ca²⁺-зависимого экзоцитоза нейромедиатора. ~70 копий на везикулу."},
    {"SNAP-25","SNAP-25 (Synaptosomal-Associated Protein 25)", "Синаптический выброс",
     "t-SNARE-белок плазматической мембраны. Два SNARE-мотива (N- и C-терминальный) соединены пальмитоилированной линкерной областью. "
     "Участвует в сборке SNARE-комплекса (SNAP-25 + Syntaxin-1A + VAMP2). "
     "Мишень BoNT/A, BoNT/C, BoNT/E. SNAP-25 полиморфизмы → ADHD. Фосфорилирование PKA (Thr138)→регуляция экзоцитоза."},
    {"STX1A",  "Syntaxin-1A (STX1A)", "Синаптический выброс",
     "t-SNARE-белок плазматической мембраны. Habc-домен → закрытая конфигурация (блокирует SNARE-сборку). "
     "Munc18-1 связывает закрытую Syntaxin-1A → стабилизирует. Munc13-1 открывает Syntaxin-1A → инициация SNARE-сборки. "
     "Регуляция: UNC-13 (Munc13) открывает, Complexin стабилизирует частично-собранный SNARE, Synaptotagmin-1→Ca²⁺ триггер."},
    {"SYT1",   "Synaptotagmin-1 (SYT1)", "Синаптический выброс",
     "Ca²⁺-сенсор быстрого экзоцитоза. 2 C2-домена: C2A (3 Ca²⁺, Kd~60µM), C2B (2 Ca²⁺, Kd~300µM). "
     "Связывание Ca²⁺→C2B+C2A взаимодействуют с мембраной+SNARE-комплексом → триггер слияния (<1ms). "
     "SYT1-KO → исчезновение синхронного выброса, сохранение асинхронного (SYT7-зависимого). Мутации → задержка развития."},
    {"SYT7",   "Synaptotagmin-7 (SYT7)", "Синаптический выброс",
     "Ca²⁺-сенсор асинхронного и долговременного выброса. Более высокое сродство к Ca²⁺ чем SYT1 (Kd~1-10µM). "
     "Медленная кинетика: SYT7→асинхронный выброс (10-100ms), поддерживающий выброс при повторной стимуляции. "
     "Также Ca²⁺-сенсор для лизосомального экзоцитоза (плазматическая мембрана)."},
    {"Munc13", "Munc13-1 (UNC13A)", "Синаптический выброс",
     "Ключевой фактор праймирования везикул. DAG/phorbol-ester рецептор (C1-домен). "
     "Munc13-1+Ca²⁺/CaM+ DAG/PKC → открывает Syntaxin-1A через MUN-домен → прайминг → ready-releasable пул. "
     "Munc13-1-KO → полное отсутствие вызванного выброса (несмотря на наличие везикул и SNARE-белков). "
     "Регулирует размер RRP и вероятность выброса p_ves."},
    {"RIM1",   "RIM1 (RIMS1 — Regulating Synaptic Membrane Exocytosis 1)", "Синаптический выброс",
     "Мультидоменный белок активной зоны. Связывает: Rab3 (везикулы), Munc13-1, ELKS, Liprin-α, RIM-BP. "
     "Организует цитоскелет активной зоны пресинаптической терминали. "
     "RIM1-KO → нарушение прайминга, уменьшение RRP, нарушение кратковременной пластичности. "
     "RIM1α фосфорилируется PKA (Ser413)→усиление выброса (пресинаптическая LTP у Aplysia)."},
    {"CPLX1",  "Complexin-1 (CPLX1)", "Синаптический выброс",
     "Регулятор SNARE-комплекса. Стабилизирует частично-собранный SNARE, предотвращая спонтанный экзоцитоз. "
     "При входе Ca²⁺: Synaptotagmin-1 вытесняет Complexin → полное сворачивание SNARE → слияние. "
     "Двойная роль: clamp (зажим) спонтанного выброса + активатор (facilitator) вызванного выброса. "
     "CPLX1-KO → гигантское увеличение спонтанного выброса (mini frequency ×10-100)."},
    {"Cav3.2",  "Cav3.2 (CACNA1H) — T-type Ca²⁺", "Ионные каналы",
     "T-type Ca²⁺ канал. Самая Ni²⁺-чувствительная из T-type (IC50 ~13 µM vs Cav3.1 250 µM). γ=9 пС."},
    {"Kv4.3",   "Kv4.3 (KCND3) — A-type K⁺", "Ионные каналы",
     "A-type K⁺ канал с быстрой N-type инактивацией. Транзиентный outward (I_to/I_A). γ=4.4 пС."},
    {"Kv3.2",   "Kv3.2 (KCNC2) — high-threshold K⁺", "Ионные каналы",
     "High-threshold K⁺, non-inactivating. Поддержка высокочастотного спайка. γ=15 пС."},
    {"Kv3.3",   "Kv3.3 (KCNC3) — high-threshold K⁺", "Ионные каналы",
     "High-threshold K⁺, A-type медленная инактивация (~200 мс). γ=35 пС."},
    {"Kv2.2",   "Kv2.2 (KCNB2) — delayed rectifier K⁺", "Ионные каналы",
     "Медленный delayed rectifier, медленнее Kv2.1. γ=14.5 пС."},
    {"Kv1.4",   "Kv1.4 (KCNA4) — A-type K⁺", "Ионные каналы",
     "A-type K⁺ с N-type инактивацией (N-концевой ball). TEA-нечувствителен. γ=9.3 пС."},
    {"Kv1.6",   "Kv1.6 (KCNA6) — delayed rectifier K⁺", "Ионные каналы",
     "Delayed rectifier, non-inactivating (NIP-домен). γ=8.2 пС."},
    {"Kir2.2",  "Kir2.2 (KCNJ12) — inward rectifier K⁺", "Ионные каналы",
     "Inward rectifier, покойный K⁺-ток. Ba²⁺-чувствителен (2.8 µM). γ=36 пС."},
    {"KCa3.1",  "KCa3.1 (KCNN4/SK4) — Ca²⁺-активируемый K⁺", "Ионные каналы",
     "Ca²⁺-активируемый K⁺ (IK), voltage-independent. TRAM-34-чувствителен. γ=25 пС, EC50 188 нМ."},
    {"TRPC3",   "TRPC3 — неселективный катионный", "Ионные каналы",
     "Неселективный катионный, DAG-активируемый. Pyr3-чувствителен. γ=60 пС, P_Ca:P_Na=1.62."},
    {"TRPM7",   "TRPM7 — chanzyme (Mg²⁺/Ca²⁺)", "Ионные каналы",
     "Chanzyme (канал+киназа), Mg²⁺/Ca²⁺-проницаемый, Mg²⁺-ингибируемый. γ=40 пС."},
};

static const ReferencePanel::CategoryGroup kGeneCategories[] = {
    {"Факторы транскрипции (IEG)",     0,  3},
    {"Факторы роста и пластичности",   4,  7},
    {"Глутаматные рецепторы",          8,  9},
    {"Скаффолд, адгезия, эндоцитоз", 10, 15},
    {"Сигнальные пути (TrkB/mTOR)",   16, 19},
    {"Факторы транскрипции развития", 20, 25},
    {"Ионные каналы",                26, 36},
    {"Синаптический выброс",         37, 45},
    {"Ионные каналы (изоформы #8)",  46, 57},
};
static constexpr int kGeneCategoryCount = sizeof(kGeneCategories) / sizeof(kGeneCategories[0]);

const ReferencePanel::GeneDesc& ReferencePanel::GetGene(int idx) {
    static const GeneDesc empty = {"???", "", "", ""};
    return (idx >= 0 && idx < GENE_COUNT_STUDIO) ? kGenes[idx] : empty;
}

const ReferencePanel::CategoryGroup* ReferencePanel::GeneCategories() {
    return kGeneCategories;
}

int ReferencePanel::GeneCategoryCount() {
    return kGeneCategoryCount;
}

// ═══════════════════════════════════════════════════════════════════
// JSON-парсер для .info формата
// ═══════════════════════════════════════════════════════════════════
static const char* JsonGetString(const char* json, const char* key) {
    if (!json || !key) return "";
    char search[256];
    snprintf(search, sizeof(search), "\"%s\"", key);
    const char* pos = strstr(json, search);
    if (!pos) return "";
    pos = strchr(pos + strlen(search), ':');
    if (!pos) return "";
    while (*pos == ':' || *pos == ' ' || *pos == '\t' || *pos == '\n') pos++;
    if (*pos != '"') return "";
    pos++;
    static char buf[4096];
    int i = 0;
    while (*pos && *pos != '"' && i < 4095) {
        if (*pos == '\\' && *(pos + 1)) pos++;
        buf[i++] = *pos++;
    }
    buf[i] = '\0';
    return buf;
}

void ReferencePanel::ParseJson(const char* json, InfoFields& out) {
    memset(&out, 0, sizeof(out));
    if (!json) return;
    snprintf(out.name, sizeof(out.name), "%s", JsonGetString(json, "name"));
    snprintf(out.version, sizeof(out.version), "%s", JsonGetString(json, "version"));
    snprintf(out.category, sizeof(out.category), "%s", JsonGetString(json, "category"));
    snprintf(out.mechanism_type, sizeof(out.mechanism_type), "%s", JsonGetString(json, "mechanism_type"));
    snprintf(out.signaling, sizeof(out.signaling), "%s", JsonGetString(json, "signaling"));
    snprintf(out.inputs, sizeof(out.inputs), "%s", JsonGetString(json, "inputs"));
    snprintf(out.outputs, sizeof(out.outputs), "%s", JsonGetString(json, "outputs"));
    snprintf(out.neuron_types, sizeof(out.neuron_types), "%s", JsonGetString(json, "neuron_types"));
    snprintf(out.subcellular, sizeof(out.subcellular), "%s", JsonGetString(json, "subcellular"));
    snprintf(out.kinetics, sizeof(out.kinetics), "%s", JsonGetString(json, "kinetics"));
    snprintf(out.function_text, sizeof(out.function_text), "%s", JsonGetString(json, "function"));
    snprintf(out.references, sizeof(out.references), "%s", JsonGetString(json, "references"));
}

void ReferencePanel::RenderField(const char* label, const char* value) {
    if (!value || value[0] == '\0') return;
    ImGui::Spacing();
    ImGui::TextColored(ImVec4(0.5f, 0.7f, 1.0f, 1.0f), "%s:", label);
    ImGui::SameLine();
    ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
    ImGui::TextWrapped("%s", value);
    ImGui::PopTextWrapPos();
}

// ── Поиск для модификаторов (case-insensitive substring) ──────────────────
static bool stristr(const char* haystack, const char* needle) {
    if (!needle || needle[0] == '\0') return true;
    if (!haystack) return false;
    while (*haystack) {
        const char* h = haystack;
        const char* n = needle;
        while (*h && *n) {
            char hc = *h, nc = *n;
            if (hc >= 'A' && hc <= 'Z') hc += 'a' - 'A';
            if (nc >= 'A' && nc <= 'Z') nc += 'a' - 'A';
            if (hc != nc) break;
            h++; n++;
        }
        if (*n == '\0') return true;
        haystack++;
    }
    return false;
}

bool ReferencePanel::MatchesModifierFilter(int type_id, const char* filter) {
    if (!filter || filter[0] == '\0') return true;
    const char* name = ModifierName((ModifierType)type_id);
    return stristr(name, filter);
}

// ═══════════════════════════════════════════════════════════════════
// Публичные методы
// ═══════════════════════════════════════════════════════════════════
void ReferencePanel::Show() {
    visible_ = true;
    current_type_id_ = -1;
    current_gene_idx_ = -1;
    cached_json_[0] = '\0';
    search_buf_[0] = '\0';
}

void ReferencePanel::ShowModifier(int type_id) {
    active_tab_ = 0;
    current_type_id_ = type_id;
    current_gene_idx_ = -1;
    visible_ = true;
    if (on_get_info && type_id >= 0 && type_id < MOD_TYPE_COUNT) {
        const char* json = on_get_info(type_id);
        if (json) snprintf(cached_json_, sizeof(cached_json_), "%s", json);
        else cached_json_[0] = '\0';
    } else {
        cached_json_[0] = '\0';
    }
}

void ReferencePanel::ShowGene(int gene_idx) {
    active_tab_ = 1;
    current_gene_idx_ = gene_idx;
    current_type_id_ = -1;
    visible_ = true;
}

void ReferencePanel::Hide() {
    visible_ = false;
    current_type_id_ = -1;
    current_gene_idx_ = -1;
}

// ═══════════════════════════════════════════════════════════════════
// Режимы: Модификаторы
// ═══════════════════════════════════════════════════════════════════
void ReferencePanel::RenderModifierBrowse() {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 60);
    ImGui::InputTextWithHint("##ref_search", "Поиск...", search_buf_, sizeof(search_buf_));
    ImGui::SameLine();
    if (ImGui::Button("×")) search_buf_[0] = '\0';
    ImGui::Separator();

    bool has_filter = (search_buf_[0] != '\0');
    int total_visible = 0;

    ImGui::BeginChild("##ref_list", ImVec2(0, 0), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);

    for (int ci = 0; ci < kModCategoryCount; ci++) {
        const auto& cat = kModCategories[ci];
        int visible_in_cat = 0;
        for (int id = cat.start_id; id <= cat.end_id; id++)
            if (MatchesModifierFilter(id, search_buf_)) visible_in_cat++;
        if (visible_in_cat == 0) continue;

        char header[128];
        snprintf(header, sizeof(header), "%s (%d)", cat.name, visible_in_cat);

        if (ImGui::CollapsingHeader(header, has_filter ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            for (int id = cat.start_id; id <= cat.end_id; id++) {
                if (!MatchesModifierFilter(id, search_buf_)) continue;
                bool selected = false;
                if (ImGui::Selectable(ModifierName((ModifierType)id), &selected, ImGuiSelectableFlags_AllowDoubleClick))
                    ShowModifier(id);
                total_visible++;
            }
        }
    }

    if (total_visible == 0)
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.2f, 1.0f), "Ничего не найдено по запросу \"%s\"", search_buf_);

    ImGui::EndChild();
}

void ReferencePanel::RenderModifierDetail() {
    if (ImGui::Button("← Назад к списку") || ImGui::IsKeyPressed(ImGuiKey_Backspace)) {
        current_type_id_ = -1;
        cached_json_[0] = '\0';
        return;
    }
    ImGui::Separator();

    if (cached_json_[0] == '\0') {
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.2f, 1.0f),
                          "Справочная информация не загружена.\n"
                          "Убедитесь, что .info файлы находятся в директории плагинов.");
        return;
    }

    InfoFields info;
    ParseJson(cached_json_, info);

    if (info.name[0]) { ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.5f, 1.0f), "%s", info.name); ImGui::Separator(); }
    if (info.version[0] || info.category[0]) {
        if (info.version[0]) { ImGui::TextDisabled("Версия: %s", info.version); ImGui::SameLine(); }
        if (info.category[0]) ImGui::TextDisabled("  Категория: %s", info.category);
        ImGui::Spacing();
    }
    if (info.mechanism_type[0]) {
        ImGui::TextColored(ImVec4(0.9f, 0.9f, 0.3f, 1.0f), "Тип механизма:");
        ImGui::SameLine(); ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextWrapped("%s", info.mechanism_type); ImGui::PopTextWrapPos();
    }
    if (info.signaling[0])       if (ImGui::CollapsingHeader("Сигнализация", ImGuiTreeNodeFlags_DefaultOpen)) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.signaling); ImGui::PopTextWrapPos(); }
    if (info.inputs[0])          if (ImGui::CollapsingHeader("Входы")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.inputs); ImGui::PopTextWrapPos(); }
    if (info.outputs[0])         if (ImGui::CollapsingHeader("Выходы")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.outputs); ImGui::PopTextWrapPos(); }
    if (info.neuron_types[0])    if (ImGui::CollapsingHeader("Типы нейронов")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.neuron_types); ImGui::PopTextWrapPos(); }
    if (info.subcellular[0])     if (ImGui::CollapsingHeader("Локализация")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.subcellular); ImGui::PopTextWrapPos(); }
    if (info.kinetics[0])        if (ImGui::CollapsingHeader("Кинетика")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.kinetics); ImGui::PopTextWrapPos(); }
    if (info.function_text[0])   if (ImGui::CollapsingHeader("Функция", ImGuiTreeNodeFlags_DefaultOpen)) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.function_text); ImGui::PopTextWrapPos(); }
    if (info.references[0])      if (ImGui::CollapsingHeader("Ссылки")) { ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x); ImGui::TextWrapped("%s", info.references); ImGui::PopTextWrapPos(); }

    ImGui::Spacing(); ImGui::Separator();
    ImGui::TextDisabled(".info: plugins/builtin/mod_%02d.info", current_type_id_);
}

// ═══════════════════════════════════════════════════════════════════
// Режимы: Гены
// ═══════════════════════════════════════════════════════════════════
void ReferencePanel::RenderGeneBrowse() {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 60);
    ImGui::InputTextWithHint("##gene_search", "Поиск...", search_buf_, sizeof(search_buf_));
    ImGui::SameLine();
    if (ImGui::Button("×")) search_buf_[0] = '\0';
    ImGui::Separator();

    bool has_filter = (search_buf_[0] != '\0');
    int total_visible = 0;

    ImGui::BeginChild("##gene_list", ImVec2(0, 0), false, ImGuiWindowFlags_AlwaysVerticalScrollbar);

    for (int ci = 0; ci < kGeneCategoryCount; ci++) {
        const auto& cat = kGeneCategories[ci];
        int visible_in_cat = 0;
        for (int id = cat.start_id; id <= cat.end_id; id++) {
            if (stristr(GetGene(id).name, search_buf_)) visible_in_cat++;
        }
        if (visible_in_cat == 0) continue;

        char header[128];
        snprintf(header, sizeof(header), "%s (%d)", cat.name, visible_in_cat);

        if (ImGui::CollapsingHeader(header, has_filter ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
            for (int id = cat.start_id; id <= cat.end_id; id++) {
                const auto& g = GetGene(id);
                if (!stristr(g.name, search_buf_)) continue;
                bool selected = false;
                char label[256];
                snprintf(label, sizeof(label), "%s##gene_%d", g.name, id);
                if (ImGui::Selectable(label, &selected, ImGuiSelectableFlags_AllowDoubleClick))
                    ShowGene(id);
                total_visible++;
            }
        }
    }

    if (total_visible == 0)
        ImGui::TextColored(ImVec4(1.0f, 0.5f, 0.2f, 1.0f), "Ничего не найдено по запросу \"%s\"", search_buf_);

    ImGui::EndChild();
}

void ReferencePanel::RenderGeneDetail() {
    if (ImGui::Button("← Назад к списку") || ImGui::IsKeyPressed(ImGuiKey_Backspace)) {
        current_gene_idx_ = -1;
        return;
    }
    ImGui::Separator();

    if (current_gene_idx_ < 0 || current_gene_idx_ >= 46) return;
    const auto& g = GetGene(current_gene_idx_);

    ImGui::TextColored(ImVec4(0.3f, 0.9f, 0.5f, 1.0f), "%s", g.name);
    ImGui::SameLine();
    ImGui::TextDisabled("— %s", g.full_name);
    ImGui::Separator();
    ImGui::TextDisabled("Категория: %s", g.category);
    ImGui::Spacing();
    ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
    ImGui::TextWrapped("%s", g.function);
    ImGui::PopTextWrapPos();
}

// ═══════════════════════════════════════════════════════════════════
// Главный Render
// ═══════════════════════════════════════════════════════════════════
void ReferencePanel::Render() {
    if (!visible_) return;

    ImGui::SetNextWindowSize(ImVec2(620, 650), ImGuiCond_FirstUseEver);

    const char* title = "Справочник###ReferencePanel";
    if (!ImGui::Begin(title, &visible_)) { ImGui::End(); return; }

    // Вкладки
    if (ImGui::BeginTabBar("##ref_tabs")) {
        if (ImGui::BeginTabItem("Модификаторы")) {
            active_tab_ = 0;
            if (current_type_id_ >= 0) RenderModifierDetail();
            else RenderModifierBrowse();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Гены")) {
            active_tab_ = 1;
            if (current_gene_idx_ >= 0) RenderGeneDetail();
            else RenderGeneBrowse();
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }

    ImGui::End();
}
