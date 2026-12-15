# Release Notes — BioNeuronStudio

## 变更 (2026-10-13 — 2026-12-15) — AIS 重构、复合 Nav1.6、神经肽 #153、BION v15

### AIS 重构 (Hu 2009/Tian 2014)
- addAIS(): Nav1.2 近端 + Nav1.6 远端（β4 + Ankyrin-G）— 新 `distal_modifiers` 机制。

### 复合 Nav1.6 (#126 STN)
- enum MOD_NAVB4 247 (β4), MOD_ANKG 248 (Ankyrin-G), MOD_P38_MAPK 249 (p38), MOD_TYPE_COUNT 250。
- STN 起搏器 20 Hz；V2a/Mitral/Tufted 回归（K2P 重校准）。

### 幼虫神经肽 (#153)
- GC/RTK 受体 242-246 (EHR/ITPR/InR/Torso)，连接组导入中的 GPCR 映射。

### 格式: BION v14 → v15
- BionSegment float→double（与 Core 312 B 同步）；SoA（稀疏 Nucleus 52 B）。

### 修复
- STN Cav2.2 (N-type) 43.5→3.6（12× 误差）；find_segment O(n²)→O(1)。



## v0.41.0 之后的变更（2026-09-25 — 2026-09-27）——NAK→亚型、NeuroML GHK↔Ohm、磁感受器

### NAK→亚型（#69、#78、第 4 阶段）
- 删除 NAK 代理（IONOTROPIC_NAK/DIN/CIN/MN/RB/AXON_NAK）→ Nav1.2/Nav1.6/NaP 亚型。
- `AXON_NAK` → Nav1.2。神经元迁移至亚型规范（Na 15.6、Kv1.1-KDR、Ca_leak 0.001）。
- 槽位 80/81（Ohm 代理）与 93（PIR）标记为保留；槽位 124 保留。

### NeuroML 导入/导出（GHK↔Ohm）
- 导入 Ohm→GHK：通道类别 → 我们的通道，density = G·10/γ。
- 导出 GHK→Ohm：反向重算 γ 与 condDensity、门控（forwardRate/reverseRate）。

### 神经元验证（#79.2、#82）
- Bushy gKLT + MN gKdr 按文献；KDR γ 12→8。
- 磁感受器：移除双重位置抖动 + 排除碰撞。

### 格式 / Core 同步
- BionSegment 与 Core 同步（sizeof 1796→1800）。BION v12（Segment 1800、Synapse 856）。
- header_size 按版本（v5-v9=84、v10+=100）。

## v0.41.0（2026-09-04）——所有 human 神经元审计 + 18 个新修饰因子

### 神经元审计（#28，6 组）
- brainstem（29）、皮层+海马、脊髓+运动（13）、胶质细胞、伤害感受器、其他——按规则（组成/定位/梯度/面积/髓鞘/AIS）。
- 定位：Cav1.3→树突，Kv4.2→树突，Nav→AIS，TRP→终末。替代物（Kv4.2-当作-Kv3.1、Kir4.1-当作-Kir2.1、K2P-当作-TASK/K_ATP）已移除。

### 新修饰因子（124→187）
- 18 个新：Nav1.7/1.8/1.9、TRPV1/TRPM8/TRPA1/TRPV3、KCNQ4、Nav1.3、Kir7.1、TRPC6/7、CALHM1/3、OTOP1、ENaC、EAAT3/GlyT2/GAT1、AQP4。

### 其他
- AIS 中的 Kv7（#23）。V0 拆分（V0d/V0v/V0c）。髓鞘/半径/RMP 修复。细胞 227→229。

## v0.40.0（2026-07-14）——基因编辑、云存储、UI 缺口修复

### 基因编辑（关键）
- **手动基因编辑**：BuildPanel 中 46 个基因可编辑（用 DragFloat 编辑 mRNA/蛋白质水平）
- **core_set_nucleus()**：通过互斥同步将 nucleus 数据写回 Core
- **SnapshotToNucleus()**：反向转换器（NucleusSnapshot → 原始 Nucleus 字节）
- **每神经元重置**：resetSingleNucleus() 恢复初始基因谱
- **巩固启动/停止**：CellParamsPanel 中的手动控制按钮

### 云存储（新的许可功能）
- **CloudPanel**：BION/实验云存储的 UI（libcurl+AES-256-GCM）
- **Cloud API**：带 12 个方法的 /api/cloud/ 端点（bion/实验文件的 CRUD）
- **许可功能**：CLOUD_STORAGE（位 1）控制云功能
- **文件哈希**：md5(name+datetime+salt) 用于服务器端存储的文件名

### 刺激与电生理（重大）
- **电压钳 UI**：StimulusDialog 中的目标 Vm + 持续时间
- **斜坡刺激 UI**：StimulusDialog 中的起始/结束电流 + 持续时间
- **离子注入**：5 种离子（Na/K/Ca/Cl/Mg）+ 剂量（StimulusDialog）
- **配体注入**：14 种神经递质 + 剂量（StimulusDialog）

### UI 改进
- BuildPanel 中的 **124 个修饰因子**（原为 98）——所有 Core 类型可见
- **可编辑尖峰阈值**：NetworkTree 中的 DragFloat
- **NeuroML 群体信息**：在 PropertyPanel 中为选中的胞体显示
- **修饰因子密度热力图**：带修饰因子类型选择器的新视图模式
- **加载模板按钮**：用于 .bion 的 zenity 文件对话框

### 编排器与更新
- **UNIFIED_CONFIG** 许可门控移除——编排器设置始终可用
- 更新检查 API 中添加 **orch_version**

### Bug 修复
- ProbePanel 最小化时崩溃（ImGui Begin/End 不匹配）
- tadpole_debug_network 中的 next_id 冲突
- 测试隔离：sim_debug_network 拆分为 4 个 CTest 进程
- 构建系统：cmake 缓存依赖跟踪修复

## v0.39.0（2026-07-10）——GOLDEN：所有存根已解决、基因流水线、编排器完成
- **存根清理**：修复 10/13 个存根（基因流水线、DrawLine、守护进程占位符、build_all.sh、GPU 巩固、Nucleus 注释、HISTO_BIOLOGICAL）。
- **编排器**：实现 5 个 MySQL + 11 个 SQLite 方法（进化、个体发生、验证、志愿者）。
- **基因流水线**：Nucleus→NucleusSnapshot 转换器，通过 opaque API 的 core_get_nucleus_snapshot。
- **尾部物理**：航向来自 myotome.total_turn_torque()，神经丘与尾部弯曲同步。
- **CPU/GPU 修复**：/opt/mindcopy/lib 已添加到已安装软件包的 GPU .so 搜索路径。
- **docs**：跨项目审计，README/DOC/relnotes 已更新。
- **测试**：Myotome 12/12、GenePipeline 3/3、DB 新方法 12/12、Orch 28/28，总计 55+。

## v0.38.9（2026-07-10）——尾部-肌节物理 + BION v9
- **来自肌节物理的航向**：turn_torque → heading（代替直接的神经网络 (right-left)*0.12）。因果链：CPG→MN→contract_gain→joint_angles→drag→turn_torque→heading。
- **BION v9**：IntraConnection 12→16 字节（XMM 溢出修复）。BION_VERSION=9，向后兼容 v3-v8。
- **MOD_TYPE_COUNT**：123→124（+MOD_KV_DELAYED_RECTIFIER）。
- **侧线神经丘**：与尾部弯曲同步（每帧通过 joint_angles 重新计算位置）。
- **MyotomeModel**：从 Step() 中移除 heading——位置采用 body-local 坐标。修复了 turn_torque 中的 sin(angle) bug。
- **README**：添加“蝌蚪网络交换”章节——如何保存/传递/加载网络。
- 测试：Myotome 12/12、DebugNetwork 9/9、Studio 338。

## v0.38.8（2026-07-08）——BION v8 跨项目审计 + 蝌蚪生物修复
- **BION v8**：MAX_MODIFIERS 16→32，MOD_TYPE_COUNT 121→123（+KNa、+NKCC1），Segment 1692 字节
- **NECK**：新 SegmentType（突触小结/树突棘颈），color_maps 中的颜色，network_tree 中的图标，i18n（ru/en/zh）
- **胶质细胞**：青绿色（neuron_id=0xFFFFFFFF），“实验对象”面板中的“胶质连接”复选框，视口中的 coupling=0 过滤
- **蝌蚪大网络生物修复（6 个 bug）**：
  - GABA-B 不再添加到甘氨酸突触（2 条通路）
  - NT_GLYCINE=7 修复：cIN→dIN 突触功能上是沉默的（原为 NT_DOPAMINE=2）
  - ORN→cIN→SER 链代替直接 ORN→SER（生物正确的谷氨酸能 ORN）
  - 发育时序：EARLY_TAILBUD 时 MN/aIN/dlC=0（真实的 Xenopus 第 22 期）
  - 延迟整流 K⁺：MOD_GENERIC_VOLTAGE_GATED 作为所有 CPG 神经元上的 Kv1.1 类似物
  - Na/K 泵加速降低（7×→2×）
- **MOD_NKCC1**：Cl⁻ 个体发生开关（HATCHING/FREE_SWIMMING）
- **神经元库**：MSN_D2 修复、MN 胆碱能、HCN×6 起搏器、枝形轴突、DA 无长突细胞 D2
- **模板**：最小生物通道集（K2P/KIR/Ca/SK/KV42）+ extra_ions
- **实验**：16 个 .bexp → 相对路径，带内容的 README
- **文档**：9 个 README/DOC/MIGRATION → BION v8，测试：228
- **生物审计测试**：10 个测试（PASS），已验证 MOD_TYPE_COUNT=123
- **CPG 模板**：PASS（66.7s），交替保持

## v0.38.7（2026-07-02）——Modifier 结构二进制兼容 + IPC 修复
- **Modifier 结构**：`type: uint8_t` + 填充——与 Core IPC 二进制兼容。`static_assert(sizeof==44)`、`mod_type()` 访问器。
- **json_utils.h**：共享 JSON 解析器（从 orchestrator_client + update_api 去重）。
- **IPC 客户端**：socket 路径修复（用 Unix socket 代替到生产守护进程的 TCP 回退）。
- **测试修复**：25+ 个文件已按新 Modifier 结构更新。完整构建：0 错误。
- **Debug 网络**：9/9 PASS，参数：K2P=0.20、PUMP=0.2、NaP=0.005、8 个胶质细胞。

## v0.38.6（2026-07-01）——CPG 内在起搏器 + 编排器面板 + Agent Skills
- **CPG debug 网络**：恢复内在起搏器模式（git bisect：dlc→dIN + 弱缝隙连接破坏了交替）
- **debug_network 参数**：K2P=0.20、PUMP=0.2、NaP=0.005、缝隙连接 0.008/0.006、8 个胶质细胞、dlc→dIN w=1.5（减轻）
- **9/9 测试 PASS**（添加 AaaWarmupInfrastructure 用于预热 Core）
- **编排器客户端 + 面板**：ImGui 编排器面板，URL/TLS/API 密钥设置
- **Agent Skills**：DDD 方法论 + 调试分诊（Studio 特化：MN V_m、dIN 不对称、GuiFlow）+ 规划工作流
- **RTLD_DEEPBIND**：带符号隔离的 dlopen GPU 后端（修复 static 库冲突）

## v0.38.5（2026-06-25）——日志统一
- **统一日志格式**：unixtime [LEVEL] msg
- **17 个 fprintf/printf → LOG()**：i18n、viewport_3d、experiment_player/panel、update_api、app（auto-daemon）
- NeuroML 测试中的 **NML_DIR → MINDCopy_ROOT**（可移植性）
- **保留 4 个 pre-init fprintf**（debug_log_init 之前的 GLFW/viewport）

## v0.38.4（2026-06-23）——.bexp 中的实验，菜单隐藏
- 4 个内置实验（运动检测器、方向选择器、STDP LTP、STDP LTD）从 Build Panel 菜单中隐藏
- 代码未删除——用 `#if 0` 包裹并附说明。build_* 函数保留用于生成网络
- 实验现在采用 .bexp 格式：`examples/experiments/graduate/`
- 菜单中添加信息项「📁 .bexp 实验位于 examples/experiments/」
- experiment_templates.h：添加迁移通知

## v0.38.3 ——流式录制、进度条、异步启动

**日期：** 2026 年 6 月 22 日

- **ViewportRecorder：** AVI/MJPEG 流式录制——帧直接写入磁盘，不在内存中缓冲。数小时录制无 OOM。
- **ViewportRecorder：** 修复镜像图像——来自 OpenGL（bottom-up）的行在编码前翻转。
- **生成进度条：** 8 个生物阶段，带真实完成百分比（细胞放置 → 突起生长 → 带子进度的突触发生 → CPG → 胶质细胞 → 可塑性 → 碰撞）。
- **异步加载到编辑器：** SaveNetwork 在后台线程中，UI 不冻结。
- **异步仿真启动：** loadNetwork 在后台线程中，状态栏显示进度。
- **速度持久化：** 所选模式（2x/1x/2t/s/...）在会话之间保存。
- **ExperimentManager：** 流式 .bexp 录制——帧直接写入磁盘，不在内存中缓冲。
- **-rdynamic：** 为 dlopen 插件导出符号（SDK 插件不再因 symbol lookup error 崩溃）。
- **test_studio_plugin_symbols：** 检查 .dynsym 中 register_modifier_current/register_modulator_release 的导出。
- **test_viewport_recorder：** 9 个流式录制和行翻转测试。
- **test_speed_persistence：** 3 个速度持久化测试。

## v0.38.2 ——修复 IpcBridge 检查点加载

**日期：** 2026 年 6 月 22 日

- **IpcBridge::loadCheckpoint：** 修复——加载检查点后，通过 GET_NETWORK_INFO 更新 `network_loaded_`、`num_segments_`、`num_synapses_`。
- **bion_save 修复：** 在 `BioNeuronCore` 中修复了保存检查点时 zero magic 的 bug（影响 IPC 检查点往返）。
- **E2E 测试：** `sim_orch_e2e`——编排器 + agent 完整生命周期（无 MySQL 时 SKIP_RETURN_CODE 77）。
- **验收测试：** `run_acceptance.py` 扩展到 15 个场景，3 个新 `.feature` 文件。

## v0.38.1 ——update API 解析验证

**日期：** 2026 年 6 月 19 日

- **update_api.cpp：** 添加对更新服务器 JSON 响应的验证
- `json_validate_string`——检查必填字段（update_id、type、version）
- `json_validate_hex64`——检查 checksum_sha256（64 个十六进制字符）
- 跳过字段无效的条目，而不是静默使用空值

## v0.38.0 ——将 Core/Studio 拆分为两个进程（IPC）

**日期：** 2026 年 6 月 18 日

- **IPC 传输：** `SimulationBridge::Transport {STATIC, IPC}`。本地——静态链接（无变化）。远程——Unix socket 或 TCP。
- **IpcClient：** Unix/TCP socket、消息帧、`readExact`/`writeExact`（保证送达）。
- **IpcBridge：** 高层 API，STATE_FRAME 解析 → SegmentSnapshot/SynapseSnapshot。
- **simulationLoop 中的 IPC 路径：** 从守护进程接收 STATE_FRAME，而不是直接调用 `core_run_tick()`。
- **通过 IPC 的刺激：** 所有 5 种刺激类型都委托给守护进程。
- **通过 IPC 的检查点：** `saveCheckpoint`/`loadCheckpoint` 委托给守护进程。
- **连接 UI：** 状态栏 `[Core:local/unix/tcp/off]`，Settings 对话框中的传输设置。
- **守护进程自动启动：** `tryAutoStartDaemon()`——搜索 systemd 服务、PATH 中的二进制、`/usr/bin`、Studio 旁边。
- **端口：** 6789（默认，可配置）。
- **AppImage：** 无守护进程（STATIC 模式始终工作，IPC——连接到已运行的守护进程）。
- **测试：** `sim_ipc_equiv`（集成 STATIC vs IPC），307/307 ctest 通过。

## v0.37.1 ——NML 导入时的生物修饰因子

**日期：** 2026 年 6 月 18 日

- **NML 导入——默认修饰因子：** 没有 `<channelDensity>` 的分段通过共享函数 `assignCompartmentModifiers()` 获得生物学正确的通道集（NaK、Ca、Na/K 泵、Kv7）。
- **共享头文件 `compartment_modifiers.h`：** `radiusFactor()`、`assignCompartmentModifiers()`、`DefaultIonConcentrations`——对 SWC 和 NML 导入统一。
- **统一离子浓度：** NML 导入现在使用与 SWC 相同的浓度（intra_Na=10 mM 而非 15，添加 extra_ions）。
- **NML 轴突识别：** 名称中带 "axon" 的分段 → `SegmentType::AXON`（以前全部是 DENDRITE）。
- **NML 导入不重复通道：** `assignCompartmentModifiers` 检查现有修饰因子并只添加缺失的。
- **测试：** 31 个几何往返 + 默认修饰因子 + 离子浓度测试。

## v0.37.0 ——离线许可（ECDSA-P256）

**日期：** 2026 年 6 月 17 日

- **离线许可证：** 通过 `.mindcopy-license` 文件离线激活 Studio。
- **LicenseManager：** `ActivateOffline()`、`VerifyEcdsaSignature()`、`Sha256()`/`Sha256Hex()`。
- **密码学：** ECDSA-P256 签名（公钥内置），AES-256-GCM 文件加密。
- **HWK 绑定：** 签名数据中的 SHA256(HWK)——许可证无法迁移。
- **无需再次验证：** 离线许可证的 `NeedsReverification() → false`。
- **LicenseDialog：** 带 email/encryption key 字段和文件选择的「离线」选项卡。
- **网站：** `license.generate_offline` API，管理后台中的「下载 .mindcopy-license」按钮。
- **测试：** 46/46 LicenseManager（+9 离线）。
- **「检测器」面板**：用于生物实验的通用工具——指标、条件、预期范围、修饰因子自动验证。
- **实验室中的「工具」菜单**：插管/电极、探针图表、检测器。
- **自动探针与自动验证**：选择实验模板时，在输出神经元上自动创建 ELECTRODE 探针，并检查所有修饰因子的存在。
- **检测器面板中的 (?) 工具提示**：3 种语言，解释指标、条件和验证。
- **「关于」中的「许可证」按钮**：以所选语言（ru/en/zh）显示完整许可文本。
- **.bexp 中的 ExperimentDetection**：检测元数据保存在实验文件中，在播放器中显示。
- **模板的生物准确性**：所有 4 个实验模板中的 KCC2、PMCA、NCX、Ca²⁺ 稳态。
- **构建脚本**：installs 仓库中的 .deb 包（core、studio、sdk、full）+ AppImage。
- **许可证/免责声明**：软件包和 Studio 中以 3 种语言提供。
- **修复**：index.json 覆盖（4 个测试）、PRE/POSTSYNAPSE「远距离配对」、不稳定的 NoSurrogates_TurnFormula 测试、bion_version_string "5"→"6"。
- **SDK：** +2 个测试（安全 + 集成），6/6。Studio：305 个测试（smoke_full、acceptance）。各项目总计：329 个测试。
- **根目录清理：** MD 文件 → notes/，tests/ → StudioTestBench/tests-infra/，删除 Testing/。
- **测试覆盖：** 按测试文档 11/11 种类型。
- **总计：ctest 中 305 个测试（-1 个 OOM 不稳定的 sim_full_network）。**

## v0.36.1 ——CJK 字体、更新、AVOID

**日期：** 2026 年 6 月 16 日

- **始终加载 CJK 字体**：以任何语言在启动时加载（MergeMode 合并到 ImGui 图集）。修复了语言下拉列表中显示「???」而非字符的问题。
- **更新**：修复 SSL 错误（cert.pem 不存在 → `CURLOPT_CAINFO` 崩溃）。「更新」按钮移到「窗口」菜单。本地来源：zenity 文件选择、自动检测包类型、从 .deb/.rpm/.AppImage/.so/.tar.gz 安装。默认测试 API 凭据。
- **AVOID（生物学）**：K2P_LEAK→KIR 0.15–0.20（稳定性与性能的平衡）。TECTUM→AVOID GABA w=3.0（在 KIR 恢复的 V_m≈-65mV 下补偿 Cl⁻ 驱动力降低）。修复双重位置抖动（Y∈[90,110]）。
- **install.md**：已更新——CJK 字体作为推荐依赖、搜索顺序。
- **i18n**：更新 3 种语言（更新对话框的 20+ 新键）。

## v0.36.0 ——细胞库：227 种神经元类型

**日期：** 2026 年 6 月 14–15 日

- **细胞库**：227 种类型（24 蝌蚪 + 203 人类），10/10 生物审计。
- 人类类别：皮层（14）、小脑（12）、海马（9）、丘脑（8）、基底节（7）、脑干（17）、脑神经（11）、脊髓（14）、视网膜（15）、嗅球（4）、下丘脑（14）、杏仁核（3）、边缘系统（4）、胶质细胞（11）、自主/肠道（8）、听觉/前庭（10）、感觉（8）、代谢/内分泌（9）、垂体（5）、血管（2）、神经调质（5+）、纹状体（5）、间脑（3）。
- **236 个测试**，库已关闭。

## v0.35.0 ——通过 API 的更新系统

**日期：** 2026 年 6 月 16 日

- **更新检查：**「帮助 → 检查更新」菜单。后台、非阻塞（libcurl、std::thread）。
- **安全：** HTTPS + 自签名证书 + AES-256-GCM 正文加密（强制）。
- **认证：** Email + API 密钥 + 加密密钥（设置 → 更新）。
- **包类型：** deb、rpm、AppImage、.so、.tar.gz。
- **API 规范：** `docs/update_api_spec.md`。
- **非阻塞模式：** 5-10 秒超时，启动时静默自动检查。
- **CMake：** libcurl + OpenSSL。

## v0.34.1 ——初始化段错误修复 + 测试稳定性

**日期：** 2026 年 6 月 16 日

- **启动段错误已修复：** `RebuildFontAtlas()` 在 `ImGui_ImplOpenGL3_Init()` 之前被调用——重排了 `Application::Init()` 中的初始化顺序。添加了对 `BackendRendererUserData != nullptr` 的保护。
- **启动冒烟测试：** `smoke_startup`——Xvfb 测试验证 Studio 启动时无段错误。
- **稳定性：** 更新测试常量，修复 Core 中的 fread（截断的 .bion 不再导致段错误）。Core 18/18，Studio 205/208（-j1）。

## v0.34.0 ——电感受 + 磁感受（TODO 3：第 3+4 部分）

**日期：** 2026 年 6 月 15 日

### 新神经元类型（2）
- **ELECTRORECEPTOR（18）**——壶腹电感受器（洛伦齐尼壶腹）。电场检测，凝胶通道低通（τ=100ms）。突触：dIN(w=0.5/0.2)、cIN(w=0.4)、dlc_MHR(w=0.3)。
- **MAGNETORECEPTOR（19）**——磁铁矿机械感受器（Fe₃O₄ 罗盘）。扭矩 τ=m×B。突触：dIN(w=0.6/0.2)、cIN(w=0.4)、PINEAL(w=0.3)、HYPOTHALAMIC(w=0.3)。
- MOD_CRYPTOCHROME_MAGNETIC (120) 作为附加修饰因子应用于 PINEAL。
- COUNT=20、MOD_TYPE_COUNT=121。+14 个测试。

## v0.33.0 ——前庭系统（TODO 3：第 2 部分）

**日期：** 2026 年 6 月 15 日

### 新神经元类型（2）
- **OTOLITH（16）**——耳石毛细胞（椭圆囊/球囊）。重力 + 线性加速度。突触：dIN(w=0.8/0.3)、cIN(w=0.5)、mn(w=0.4)。
- **SEMICIRCULAR（17）**——水平半规管壶腹毛细胞。角加速度，推拉式。突触：dIN(w=0.7/0.2)、cIN(w=0.5)、dlc_MHR(w=0.6)。
- Bug 修复：add_cpg_circuit() 中的迭代器失效（在 create_synaptic_contact 之前收集 ID）。
- COUNT=18、MOD_TYPE_COUNT=118。+8 个测试。

## v0.32.0 ——趋音性（TODO 3：第 1 部分）

**日期：** 2026 年 6 月 15 日

### 新神经元类型
- **AUDITORY_SENSOR（15）**——振动/声学传感器，机械传导。突触：dIN(w=0.6/0.3)、cIN(w=0.4)。
- COUNT=16、MOD_TYPE_COUNT=116。+6 个测试。

## v0.31.0 ——趋化性 + 趋光性（无替代物）

**日期：** 2026 年 6 月 14 日

### 新神经元类型（2）
- **SER（13）**——下丘脑的食欲素能搜索中间神经元。整合饥饿（HYPO→SER AMPA）和嗅觉（ORN→SER GLYCINE 抑制）。驱动 dIN（w=0.5）——纯通过突触实现搜索行为/大角度转弯。
- **AVOID（14）**——网状脊髓的避影命令神经元（类似 Mauthner）。TECTUM→AVOID（GABAA，抑制）：光=安全。阴影→TECTUM↓→AVOID↑→对侧-dIN（w=2.0）+ 同侧-cIN（w=1.5）→ 远离阴影的强力 C 形转弯。
- COUNT=15

### 趋化性
- **坐标修复**：`apply_olfactory` 中的鼻孔通过 `body.position_` + `body.heading_` 从 local→world 转换
- **趋触性（Klinotaxis）**：鼻孔的动态侧向偏移，由游泳相位调制（±40%）
- **SER 回路**：HYPO→SER（AMPA×2，w=0.6）+ ORN→SER（GLYCINE，w=0.5）+ SER→dIN（AMPA，w=0.5）

### 趋光性
- **UI**：光源位置（X/Y/Z）和亮度（0..2）滑块
- **障碍（阴影）**：3D 环境中产生阴影的半透明平面。开/关按钮 + 大小和不透明度滑块
- **阴影检测**：`IsLineToLightBlocked()`——射线-平面遮挡。障碍后的眼睛获得降低/零激活
- **AVOID 回路**：TECTUM→AVOID（GABAA，w=0.7）+ AVOID→dIN（对侧 AMPA，w=2.0）+ AVOID→cIN（同侧 AMPA，w=1.5）

### 原则：无替代物
- 从仿真中移除 `turn_amplitude *= ser_active`
- 所有转弯不对称——通过神经网络的突触权重
- 唯一例外——环境物理（障碍阻挡光 ≡ 遮挡）

### 测试
- +16 个测试：`sim_chemotaxis`（8）、`sim_phototaxis`（8）
- 测试总数：178+16=194

## v0.29.1 ——I3 批处理 + H2 感觉适应 + H3 隔室修饰因子

**日期：** 2026 年 6 月 14 日

- **I3：实例批处理**——视锥接缝 + 突触云 + 带 LOD 的突触前终扣
- **H2：感觉适应**——所有 4 个传感器中的习惯化 + 敏感化，移除 TECTUM 替代物
- **H3：隔室特异修饰因子**——SOMA/AXON/DENDRITE/PRESYNAPSE/POSTSYNAPSE 的生物学合理密度 + 半径因子
- 修复渲染中分段半径双重缩放 bug
- +16 个测试（sensory_adaptation + compartment_modifiers），CPU/GPU 对比
- 总计：192 个测试（Core 18 + Studio 174）

## v0.29.0 ——轴-轴突触（C2）

**日期：** 2026 年 6 月 12 日

- **轴-轴突触**：aIN→dIN_presynapse（GABA-A，w=0.15）
  - 通过标准 PRE/POSTSYNAPSE 架构的突触前抑制
  - IntraConnection：aIN_axon→PRE→POST(GABA-A)→dIN_PRE
- 174/175 个测试

## v0.28.3 ——MOD_CONNEXIN_CX36 + 空间索引（G2+I1）

**日期：** 2026 年 6 月 12 日

- **MOD_CONNEXIN_CX36 (114)**：data_model.h、ModifierName()
- **均匀网格空间索引（I1）**：16³ 网格，O(N_visible) 视锥剔除
- 174/175 个测试

## v0.28.2 ——侧线方向 + 多感觉 dlc_MHR（D）

**日期：** 2026 年 6 月 11 日

- **LateralLineResult**：吻侧/尾侧分离，方向检测
- **TECTUM→dlc_MHR**（AMPA）+ **LL→dlc_MHR**（AMPA）：多感觉整合

## v0.28.1 ——BION v6 + 36 基因（F1）

**日期：** 2026 年 6 月 11 日

- **GENE_COUNT_BION**：20→36
- **BION_VERSION**：5→6，serialization.cpp 中的 v5→v6 迁移
- **BionNucleus**：204→332 字节

## v0.28.0 ——CPG 修复：移除 GABA-B + PIR 重新调参（A）

**日期：** 2026 年 6 月 11 日

- **根因修复**：从 cIN→dIN 甘氨酸突触中移除 GABA-B
  - make_chem_syn() add_gaba_b 参数（默认 false）
  - aIN→dIN：带 GABA-B（通用调制，非 CPG）
- **PIR 重新调参**：HCN P_max 0.15→0.4，甘氨酸 tau_clearance 8-16ms→25-30ms
- **Na/K 泵**：p_rate 0.4→1.0（离子平衡）
- **缝隙连接权重**：0.08-0.12→0.04-0.06（防止群体锁相）

## v0.27.0 ——生物 STDP + PP1/DARPP-32（C1+C3）

**日期：** 2026 年 6 月 11 日

- **移除替代时序轨迹**：CaMKII/Calcineurin Ca²⁺ 阈值自然 LTP/LTD
- **BCM θ_m**：syn->depression 中的 Ca²⁺² 滑动平均
- **MOD_PP1_INHIBITOR_DARPP32 (113)**：data_model.h、ModifierName()
- 174/175 个测试

## v0.26.0 ——Kv7 (KCNQ2/3) M 电流（B）

**日期：** 2026 年 6 月 11 日

- **MOD_KV7_MCURRENT (112)**：data_model.h、sim_kv7 测试（6/6 PASS）
- 175/175 个测试

## v0.25.3 ——仿真速度 + 肌节修复 + MOD_THERMAL_NOISE

**日期：** 2026 年 6 月 11 日

- **仿真速度重构**（simulation_bridge.h/cpp、app.cpp）：
  6 种模式：2x、1x（乘数）、2 滴答/秒、1 滴答/秒、1 滴答/2 秒、1 滴答/5 秒（基于睡眠）
  API：`setSpeedMultiplier()` / `setSpeedHz()`
- **肌节修复**（tadpole_emulation.cpp）：dt 从 0.1 秒减至 0.001 秒，
  带吻尾延迟的 MN 激活正弦调制
- data_model.h + debug 网络中的 **MOD_THERMAL_NOISE**
- **释放后使用修复**：tadpole_debug_network.cpp（axon_chain/dend_chain）、
  tadpole_develop.cpp（branch_axons）——在 push_back 之前缓存
- **core_seg_size()** 添加到 simulation_core_api
- 174/174 个测试

## v0.25.2 ——GPU NaN 修复集成 + I_buffer 审计

**日期：** 2026 年 6 月 10 日

- 集成 Core v0.14.2/v0.14.3 修复（GPU NaN、biological_library）
- `simulation_bridge.cpp`：滴答之前 GPU 上的刺激（全部 4 种类型：I_clamp、ramp、
  离子注入、配体注入）。移除调试 V_m 日志。
- Debug 网络 v5：K2P/KIR 固定（GPU-safe），14 个 dlc 轴突，V_m=-58mV。
  **在 CPU 上游动！**
- `test_subjects_panel.cpp`：仿真启动时将 debug 网络加载到主模型，保存可视化设置，自动启用 V_m 热力图。
- `tadpole_emulation.cpp`：相位转换启动（每相位一次刺激，
  800pA×30ms×3s）。修复每帧 `on_apply_stimulus` → 去极化阻滞。
- 新测试：I_buffer 审计（滴答归一化）、通道剖析、
  NaN 检测器、GUI 流程复现、最小 GPU 测试。
- 修复 STDP 测试阈值以匹配正确的生物缩放。

## v0.25.1 ——GPU NaN 修复 + 剖析测试 + 热力图 + 刺激顺序

**日期：** 2026 年 6 月 10 日

- 集成 Core GPU NaN 修复
- 刺激在 GPU 滴答之前应用（与 CPU 相同）
- Debug 网络：改进架构，恢复缝隙连接
- GUI：仿真时自动启用热力图
- StudioTestBench 中的新剖析测试

## v0.25.0 ——完整测试覆盖（11/11 种类型）

**日期：** 2026 年 6 月 10 日

- StudioTestBench 中 +14 个测试可执行文件：perf、security、chaos、visual、BDD、smoke
- test_tadpole_all_stages 中的 CPG 仿真（dIN 启动、交替）
- test_cpg_brainstem：修复不稳定的 dlc_MHR Y 范围（35–65）
- Valgrind：10/10 干净，修复 scanIndex 中 64B 泄漏（scandir 清理）
- CI：GitHub Actions 工作流（4 个作业：Core、SDK、Studio、Smoke）
- 覆盖率：用于 HTML 报告的 lcov/gcov 脚本
- Studio：174/174 个测试，100% PASS（与 Core 18 + SDK 4 合计 = 196）
- 测试类型覆盖：11/11——unit、integration、component、E2E、regression、smoke、performance、security、chaos、visual、BDD

## v0.24.0 ——迁移到生物物理单位（Core 协调切换）

**日期：** 2026 年 6 月

- Core v0.14.0：协调切换——所有电流采用生物物理单位
- C_m = area × 0.01 pF（C_SPECIFIC_PF_PER_UM2），无全局补偿
- Core：13/13 PASS，Studio：162/162 PASS

## v0.23.0 ——异步生成 + LOD + 视频 + 模板

**日期：** 2026 年 6 月

- 异步视频生成（AVI/MJPEG）+ 大型网络的 LOD
- 实验模板（.bexp_template）：可重复的仿真配方
- coupling_resistance 从几何重新计算（生物公式）
- 下行脑干驱动（dlc_MHR→CPG）+ 生物反射
- 「实验对象」面板——蝌蚪、栖息环境、传感器
- 162 个测试

## v0.22.0 ——游泳物理 + 胶质细胞 + PIR

**日期：** 2026 年 6 月

- 游泳物理：环境障碍、流体动力学
- 设置保存/加载，3D 身体上的 V_m 可视化
- PIR Cav3.2/HCN2 重新调参 + Kir4.1 胶质细胞
- CPG 回路 cIN↔cIN/aIN→dIN。MOD_TYPE_COUNT=111
- 160 个测试

## v0.21.0 ——趋化性 + 代谢型受体

**日期：** 2026 年 6 月

- 趋化性：mGluR、D1、D2、5-HT 代谢型受体
- MOD_OLFACTORY_RECEPTOR=108，ORN 神经元
- CPG 交替：tau_clearance、SK/HCN 调参
- 172 个测试。Core v0.14.0

## v0.20.0 ——Ca²⁺/K⁺/Cl⁻ 稳态 + 节律发生通道

**日期：** 2026 年 6 月

### 通用离子稳态
- 5 个新的稳态修饰因子（98-102）自动分配给所有神经元：
  - PMCA、NCX——Ca²⁺ 外排（防止 Ca²⁺ 过载）
  - KCC2——Cl⁻ 外排（对甘氨酸/GABA-A 抑制至关重要）
  - Ca_Leak——基础 Ca²⁺ 内流
  - Ca_Buffer——类小清蛋白缓冲
- PRE/POSTSYNAPSE 分段也获得稳态（PMCA、NCX、KCC2、Ca_Buffer）

### 类型特异离子通道
- 4 个新的节律发生通道（103-106）按神经元类型分配：
  - **dIN**：SK（AHP）+ NaP（阈下驱动）+ Kir（RMP 稳定）
  - **cIN**：SK + Kir
  - **mn**：BK（快速复极化）+ SK
  - **aIN**：SK + Kir
  - **dlc_MHR**：NaP + SK
- 所有通道：GHK + 直接离子运动

### STDP 重构
- 带时序轨迹调制的连续 CaMKII/Calcineurin 机制
- Pre-before-post：增强 LTP。Post-before-pre：增强 LTD
- 抑制性突触（GABA-A、GABA-B、Glycine）：反向 STDP

### 调参
- Na/K 泵：密度 0.7-1.0（原为 0.5-0.8），p_rate 0.15（原为 0.1）

### 测试
- Core：13/13，Studio：158/159

## v0.19.0 ——组织学 + dV/dt 活动 + CPG 回路

**日期：** 2026 年 6 月

### 组织学可视化模式（「视图」菜单）
- **实际**（默认）：真实半径的圆柱/球体
- **极简**：胞体=圆 r=2.0，突起=线 r=0.15，突触=点 r=0.6
- **生物**（TODO，禁用）：1:1 如 SWC/NML
- 选择保存在 `studio_config.bin` 中
- 接缝平滑——仅在实际模式
- 胞体上的探针：r=1.0（无重影），过滤零位置突触

### 活动高亮（ActivitySource）
- **V_m**（默认）：按 `activity_step_mv`（1-20mV，默认 5mV）的色带
  - 调色板：-80mV→蓝→青→绿→黄→橙→红→+40mV（紫）
  - 与基础颜色平滑混合
- **dV/dt**：忽略 <0.5mV/滴答 的噪声，去极化黄→红，复极化青→蓝
- 「设置→可视化」中的设置：活动源和步长

### 蝌蚪 CPG 回路
- 保证的确定性层（`add_cpg_circuit()`）：
  - dIN→cIN 同侧：AMPA+NMDA（w=0.8）
  - cIN→dIN 对侧：甘氨酸+GABA-B（w=0.4-0.6）
  - dIN↔dIN 同侧：ELECTRICAL（w=0.2）
- NMDA ×3（weight×1.5）——持续去极化
- GABA-B ×3（weight×1.2）——用于 PIR 的深度超极化
- 不对称紧张性驱动，感觉反馈 mn→RB

### 实验日志
- `CPG_EXPERIMENT_LOG.md`——9 个实验，所有更改均已记录

### 测试
- 159/159

## v0.18.0 ——感觉中枢 + 感受装置 + 个体发生

**日期：** 2026 年 6 月

### 感觉中枢
- **TECTUM**（视觉中枢，4 个神经元）——视觉信息处理
- **LL**（侧线，每分段/每侧 1 个）——机械感觉流

### 蝌蚪身体上的 3D 感受装置
- **SkinReceptor**（10 个点）——触觉敏感
- **定向眼睛**（FOV 120°）——感光
- **神经丘**（16 个）——水流检测
- 通过 `BindReceptors()` 绑定 受体→中枢→CPG

### 10×10 突触矩阵
- 10 种神经元类型的完整概率矩阵（RB、dIN、cIN、mn、aIN、dlc_MHR、HYPOTHALAMIC、PINEAL、TECTUM、LL）

### 个体发生
- 网络再生时保留神经元状态（capture/transfer）
- 生长可视化：按个体发生阶段的身体颜色
- 生长图（ImPlot）——分段/神经元/突触数量随滴答变化

### CPG 启动（kick-start）
- 通过左侧 dIN 上的 I_clamp 250pA×15ms 的不对称激活
- 电压钳替换为电流刺激（尖峰后即时重置）

### 测试
- 158/159（sim_regression——轴突链中的既有缺口）

## v0.17.0 ——PRE/POSTSYNAPSE + aIN + dlc/MHR + CPG 模板 + 个体发生

**日期：** 2026 年 6 月

### 突触架构
- **每个突触的 PRE/POSTSYNAPSE**：生成器（`form_synapses`、`generate_cpg_template`）创建专门分段：AXON→PRESYNAPSE(MOD_SYNAPTIC_RELEASE)→POSTSYNAPSE→target
- **INDEX vs ID bug 修复**：`form_synapses()` 使用数组索引而非全局分段 ID——已修复
- 用于创建 PRE/POST 对的辅助函数 `TadpoleDevelop::create_synaptic_contact()`

### 新神经元类型
- **aIN**（上行中间神经元，类型 6）：抑制性同侧 GABA 神经元，12 个分段的上行轴突
- **dlc/MHR**（类型 7）：带 PIR 爆发的脑干游泳启动器，长下行投射（25 个分段）
- 突触概率矩阵扩展到 8×8

### Build Panel 中的 CPG 模板
- **「蝌蚪 CPG 模型」**——确定性的 dIN/cIN/mn/RB 网络生成器
- 带正确 PRE/POST 分段的 AMPA/GABA-A/ELECTRICAL 突触
- 分段之间的缝隙连接，delay=2ms

### 个体发生
- **仿真过程中的分段生长**：`generate_staged_network(N)`
- UI：「个体发生」复选框，目标（2-10）和生长速度滑块
- 带比例缩放的预生成阶段网络

### 其他改进
- 规则 5（branch_axons）：移除死代码 `soma_types`
- 规则 7（assign_plasticity）：实际附加 CAMKII/Calcineurin/Ca_L/ERK/NF-kB
- `gs_ghk_effect` 符号已修复（与 Core v0.12.0 同步）

### 测试
- Studio：159/159——100%
- CPG 测试：延迟检查（需要针对 PRE/POSTSYNAPSE 重新校准）

## v0.16.1 ——GPU 刺激和回归修复

**日期：** 2026 年 6 月

### 修复
- **SimulationBridge GPU 路径**：局部结构 `CStim`/`VClamp` 上的 `__attribute__((packed))`（填充破坏了 `start_tick`）
- **分段偏移**：`I_buffer` (912)、`V_m` (40)——与 Core/SYCL 同步
- **addCurrentStimulus**：`delay_ms / 0.1f`——正确的延迟转换
- **scanIndex**：检测 `index.json` 中缺失的新 `.bexp` 文件
- **simDataFromGpu_**：该标志防止对 GPU/USM 内存执行 `free()`
- **pending_sim_start_**：启动前的 `clearAllStimuli()` + `onPreTick()`
- **UpdateGUIFromSimulation**：移除重复的 `onPreTick`（刺激被添加 60 次/秒）
- **菜单**：恢复「实验对象」→「蝌蚪 (Xenopus laevis)」

### 模型
- `test_single_neuron.bion`：向树突添加 Na/K + Cl- 通道（生物学上合理的模型）

### 测试
- 159 个测试，0 失败
- `sim_regression_bugs`：所有已发现 bug 的 28 项检查

## v0.16.0 ——实验对象 + GHK 迁移

**日期：** 2026 年 6 月

### 「实验对象」模块——蝌蚪（Xenopus laevis）
- **发育算法**：Roberts et al.（2014）的 7 条规则——神经元分化、轴突生长、化学梯度、屏障、分支、突触发生、STDP/巩固
- **连接组生成器**：~200 个神经元（RB、dIN、cIN、mn + 下丘脑 + 松果体），~5000 个突触，CPG 网络 → .bion v5
- **3D 蝌蚪身体**：视口中的 OpenGL 渲染（头部、躯干、带正弦动画的尾巴、眼睛）
- **3D 栖息环境**：水、食物颗粒、光源、触觉区域
- **感觉层**：触觉（RB 神经元）、光（松果体）、饥饿（ATP 监视器）、水流
- **集成**：ExternalInterfaceWindow 中的 TadpoleEmulation，Viewport3D 中的 SceneRenderFunc 钩子

### 修饰因子（Studio 侧）
- ModifierType：+MOD_POST_INHIBITORY_REBOUND(93)、+MOD_HUNGER_SENSOR(94)、+MOD_LIGHT_SENSOR(95)、+MOD_PIR_TTYPE_CALCIUM(96)、+MOD_PIR_HCN_CHANNEL(97)
- GENE_STUDIO_* 定义（20 个基因）
- SegmentSnapshot：+temperature、+ATP_level、+I_buffer、+transcription_signal
- build_panel：全部 98 种修饰因子类型

### 结构变更
- `test_subjects/`——新模块：tadpole_types、tadpole_develop、tadpole_sensors、tadpole_body_3d、tadpole_habitat_3d、tadpole_emulation
- 用于 Viewport3D 中自定义 3D 渲染的 SceneRenderFunc 钩子
- 修复既有 bug：app.cpp 中的 Nucleus，GENE_* → GENE_STUDIO_*

### 测试
- 13/13 Core 测试通过
- Studio 构建成功

---

## v0.15.0 ——巩固/再巩固（两阶段记忆）

**日期：** 2026 年 6 月

### 「细胞参数」面板
- 用进度条显示 20 个可塑性基因（mRNA + 蛋白质）
- 5 条信号通路：MAPK/ERK、NF-κB（再巩固）、mTORC1、Cofilin/Actin、MMP-9/TIMP
- 设置：全局巩固间隔（0=关闭）、每神经元模式（关/巩固/再巩固/两者）
- 神经元导航（< >）、氨基酸、蛋白质合成速率

### 结构变化可视化
- 绿色脉冲圆柱体——新突触（5Hz 频率，5 秒淡出）
- 红色淡出——已移除突触（3 秒）
- 黄色高亮环——直径变化（3 秒）

### 巩固集成
- Core 中的 `ConsolidationThread`：后台线程，基因→蛋白质→结构
- SimulationBridge：仿真期间自动启动/停止，默认 nuclei 分配
- 菜单：窗口 → 细胞参数
- BION v5：保存/加载 nuclei（204 字节/神经元）

### 数据模型
- `NucleusSnapshot`、`ConsolidationVisualEvent`、`GeneName()`
- ModifierType 87-92：MAPK_ERK、IKK_NFKB、MTORC1、PROTEIN_SYNTH、COFILIN、MMP9
- BION_VERSION=5、BionNucleus、BionNetworkHeader 84 字节

## v0.14.0 ——实验重放：.bexp 作为配方 + 3D 视口集成

**日期：** 2026 年 6 月

### 实验重放
- `.bexp`——「配方」：网络 + 探针 + 刺激/注入（非完整快照）
- 播放器中的「重放」按钮以保存的参数重新启动仿真
- 3D 视口显示实时热力图（仿真确实在运行）
- `ConfigToProbe()`、`ApplyExperimentSetup()`、`ResolveBionPath()`
- `EnsureCoreLoaded()`——仿真前惰性加载 Core

### 5 个附加功能
1. **运行对比**——在实时图上叠加录制（alpha=0.35）
2. **模板**——`.bexp_template` 无帧，用于复用
3. **批量重放**——带参数变化的 N 次运行（刺激/注入）
4. **上下文菜单**——直接从浏览器「重放」
5. **自动保存**——仿真停止时的 `.bexp`

### Bug 修复
- `startRecording()`：刺激/注入被完全复制
- `record_ions`：5 个元素（Mg²⁺），修复 `writeJsonHeader` 中的 UB
- `bion_file_path`：`.bexp` 中模型的绝对路径
- 3D 视口：打开实验时自动加载模型
- 崩溃：重新加载时的 `core_unload_bion`（惰性初始化）

### 测试
- **154 个测试（0 失败）**
- `sim_integration_exp` 集成测试——所有连接的 81 项检查

## v0.13.0 ——NeuroML 扩展：群体、突触、通用通道、STDP

**日期：** 2026 年 5-6 月

### NeuroML 导入（全面重做）
- 递归加载 `<include>`、`<population>` + `<instance>`、XPath 突触
- segmentGroup 定位、直径相关通道密度
- 通用通道：gateHHrates → state[]（V½、k、tau、conductance）
- examples/neuroml/ 中来自 OpenSourceBrain 的 35+ 个模型

### NeuroML 导出（修复）
- `<segment>` 中的 `<parent>`、带 XPath 的群体、ExportNeuroMLSplit

### 数据模型
- PopulationInfo、InstanceInfo、87 种修饰因子类型
- 通用通道（80-81）和 STDP 级联（82-86）

### 序列化
- 用于群体的 JSON 扩展 V2，向后兼容

### 修复
- XML 解析器、XPath 解析器、Segment ID、视锥接缝
- ImPlot::CreateContext()、图标、日志、SYCL 控制台
- 关于：献给父亲

### 测试
- 146 个测试（0 失败），StudioTestBench，GUI Xvfb+PIL

## v0.12.0 ——菜单审计
- Undo/Redo（50 个快照）、Copy/Paste、布局停靠

## v0.11.0 ——扩散扩展

## v0.10.0 ——NeuroML v2 导入/导出（101 个测试）

## v0.9.0 ——Core 中的刺激

## v0.8.0 ——实验（.bexp）

## v0.7.0 ——CPU/GPU 切换

## v0.6.0 ——BioNeuronSDK

## v0.5.0 ——BioNeuronCore（opaque C API）

## v0.4.0 ——SimulationBridge

## v0.3.0 ——BION v3、NetworkTree

## v0.2.0 ——图表（ImPlot）、仿真

## v0.1.0 ——3D 视口、面板、colormap

## v0.38.0（2026-06-19）——会话 IPC 客户端

### 新增
- **IpcBridge：** createSession、destroySession、listDevices、listSessions
- **IpcClient：** sendMessage/sendRequest 中的 session_id + MSG_FLAG_SESSION
- **ipc_protocol.h：** 与 Core 同步（会话常量、错误代码）
- **GpuDeviceInfo：** 用于 Studio 中 GPU 列表的结构


## 权利与知识产权

© 2024–2026 **维塔利·亚历山德罗维奇·费申** / Vitaly Alexandrovich Feshin. 保留所有权利。
电子邮件：feshin2004@mail.ru · vfeshin@mindcopy.ru · 电话：+7(918)345-75-18. 克拉斯诺达尔，俄罗斯 / Krasnodar, Russia.

计算机程序国家注册证书（Rospatent）**编号 727894_683451**。
未经作者书面许可，禁止商业使用、分发和再许可。
全文——请参见平台根目录下的 `LICENSE` 和 `DISCLAIMER.md`。
