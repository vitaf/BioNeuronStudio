// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#pragma once
#include "data_model.h"
#include <functional>
#include <glm/glm.hpp>
#include <unordered_map>
#include <string>

struct HistologyConfig;  // forward-declare из histology_panel.h

// Хук для кастомного 3D-рендера (тело головастика, среда обитания и т.д.)
using SceneRenderFunc = std::function<void(const glm::mat4& view, const glm::mat4& proj)>;

struct CameraState {
    float theta = 0.0f;      // Азимут (радиан)
    float phi = 0.8f;        // Зенит (радиан)
    float distance = 50.0f;  // Расстояние от цели
    float target_x = 0.0f;
    float target_y = 0.0f;
    float target_z = 0.0f;
    float fov = 45.0f;
    float near_plane = 0.1f;
    float far_plane = 5000.0f;  // 100→5000: +20× глубинная точность на средних дистанциях
};

// ── Результат ray casting ────────────────────────────────────────────────
struct HitResult {
    bool hit = false;
    uint32_t segment_id = 0;
    float distance = 0.0f;
};

class Viewport3D {
public:
    Viewport3D() = default;
    ~Viewport3D();

    // Инициализация / очистка
    bool Init();
    void Shutdown();

    // Основной цикл рендера вьюпорта
    void Render(const NetworkModel& model, int width, int height, bool live_simulation = false,
                const HistologyConfig* histo_cfg = nullptr);

    // Захват пикселей из FBO для записи видео (RGB24, top-down)
    bool CapturePixels(int w, int h, uint8_t* out_rgb);

    // Вычисление модельной матрицы сегмента (статический, чистые вычисления)
    static void ComputeSegmentModel(const SegmentSnapshot& seg, float* out_model16, float& out_radius);

    // Доступ к камере
    CameraState& Camera() { return camera_; }
    const CameraState& Camera() const { return camera_; }

    // Авто-фит камеры под модель
    void FitCameraToModel(const NetworkModel& model);

    // Переинициализация GL-ресурсов после потери контекста
    void RequestGLReinit() { gl_needs_reinit_ = true; }

    // Ray casting
    HitResult CastRay(float mouse_x, float mouse_y, int vp_width, int vp_height,
                      const NetworkModel& model);

    // Колбэк выбора
    std::function<void(uint32_t)> on_segment_selected;
    // Колбэк перемещения сегмента (id, новая позиция)
    std::function<void(uint32_t, Vec3)> on_segment_moved;
    // Колбэк привязки (снапа): вызывается когда сегмент примагничен к другому и отпущен
    std::function<void(uint32_t moved_id, uint32_t target_id)> on_segment_snapped;
    // Колбэк поворота сегмента (id, новый direction, старый direction)
    std::function<void(uint32_t, Vec3, Vec3)> on_segment_rotated;
    // Колбэк правого клика по сегменту (для контекстного меню)
    std::function<void(uint32_t)> on_segment_right_clicked;
    // Колбэк начала gizmo-операции (перед первым изменением позиции/поворота)
    std::function<void()> on_gizmo_begin;

    // Кастомный 3D-рендер (тело головастика, среда и т.д.)
    void AddSceneRenderer(const std::string& key, SceneRenderFunc func) {
        scene_renderers_[key] = std::move(func);
    }
    void RemoveSceneRenderer(const std::string& key) {
        scene_renderers_.erase(key);
    }

    static constexpr float kSnapThreshold = 5.0f;

private:
    // Шейдеры
    unsigned int shader_program_ = 0;
    unsigned int instanced_shader_ = 0;  // instanced-вариант для массовой отрисовки
    unsigned int grid_shader_ = 0;

    // LOD geometry levels
    struct LODGeometry { unsigned int vao = 0, vbo = 0, ebo = 0, index_count = 0; };
    static constexpr float kLOD0MaxDist = 500.0f;
    static constexpr float kLOD1MaxDist = 1500.0f;
    static constexpr int kLODLevels = 3;

    // Геометрия: 3 уровня LOD для цилиндра, сферы и диска
    LODGeometry cylinder_lod_[3];
    LODGeometry sphere_lod_[3];
    LODGeometry disc_lod_[3];

    // Instanced rendering: per-instance data (model matrix + color + radius)
    unsigned int instance_vbo_ = 0;
    static constexpr size_t kInstanceStride = 84; // 4*vec4 + vec3 + float + float = 84 bytes
    static constexpr size_t kMaxInstances = 100000;
    std::vector<float> instance_buffer_;  // переиспользуемый буфер для glBufferSubData

    // Frustum planes для куллинга
    float frustum_planes_[6][4];  // 6 плоскостей, каждая: a,b,c,d

    // Кеш model-матриц (обновляется при model.dirty или изменении числа сегментов)
    size_t cached_seg_count_ = 0;
    bool   cached_dirty_ = false;
    std::vector<float> cached_models_;       // 16 floats × N сегментов
    std::vector<float> cached_radii_;        // bottom radius × N сегментов
    std::vector<float> cached_taper_radii_;  // top radius (био-taper) × N сегментов

    // Кеш joint-трансформаций и LOD-групп (обновляется при dirty или изменении числа соединений)
    struct JointInstance { float model[16]; float r_bottom, r_top; size_t seg_a_index; };
    std::vector<JointInstance> cached_joints_;
    std::vector<size_t> joint_groups_[3];        // индексы в cached_joints_ по LOD
    std::vector<size_t> synapse_cloud_groups_[3]; // индексы в model.synapses по LOD
    std::vector<size_t> bouton_groups_[3];        // индексы в model.synapses по LOD (пресинаптические бутоны)
    size_t cached_joint_conn_count_ = 0;
    bool   cached_show_glial_   = false;

    // ID→index для быстрого поиска сегментов (find_segment O(N)→O(1))
    std::unordered_map<uint32_t, size_t> seg_id_to_index_;

    // Сетка
    unsigned int grid_vao_ = 0, grid_vbo_ = 0;
    unsigned int grid_vertex_count_ = 0;

    // Batched line rendering (синапсы + intra-connections)
    unsigned int line_vao_ = 0, line_vbo_ = 0;
    std::vector<float> line_verts_;  // 9 floats на вершину: pos(3)+normal(3)+color(3)

    // Framebuffer для рендера в текстуру
    unsigned int fbo_ = 0, fbo_texture_ = 0, fbo_depth_ = 0;
    int fbo_w_ = 0, fbo_h_ = 0;
    bool gl_needs_reinit_ = false;

    // Камера
    CameraState camera_;

    // Мышь
    bool dragging_ = false;
    bool panning_ = false;
    bool right_dragging_ = false;
    double last_mx_ = 0, last_my_ = 0;
    bool guizmo_active_ = false;
    bool segment_was_clicked_ = false;
    bool rotate_mode_ = false;
    bool rotate_started_ = false;
    Vec3 old_rotation_dir_ = {0, 1, 0};

    // Методы
    void CompileShaders();
    void BuildCylinderGeometry(int slices, int lod);
    void BuildSphereGeometry(int slices, int stacks, int lod);
    void BuildDiscGeometry(int slices, int lod);
    void BuildGridGeometry(float size = 100.0f, float step = 5.0f);
    void SetupFramebuffer(int w, int h);

    void DrawCylinder(Vec3 p1, Vec3 p2, float radius, Color color);
    void DrawFrustum(Vec3 p1, float r1, Vec3 p2, float r2, Color color);
    void DrawLine(Vec3 p1, Vec3 p2, Color color, bool dashed, bool double_line);
    void DrawGrid();
    void DrawSegment(const SegmentSnapshot& seg, const NetworkModel& model,
                     bool is_selected, bool wireframe, bool live_simulation = false);
    // Орбитальная камера: управление
    void HandleMouseInput(int vp_width, int vp_height, const NetworkModel& model);

    // Guizmo для перемещения выделенного сегмента
    void RenderGuizmo(const NetworkModel& model, int vp_width, int vp_height);

    // Сфера-индикатор (для отображения точки привязки)
    void DrawSphere(Vec3 center, float radius, Color color);

    // ── Spatial index (uniform grid) ──
    struct GridCell { std::vector<size_t> segment_indices; };
    void BuildSpatialGrid(const NetworkModel& model);
    bool CellInFrustum(int cx, int cy, int cz) const;
    std::vector<GridCell> grid_cells_;
    Vec3  grid_min_ = {0,0,0}, grid_max_ = {1,1,1}, cell_size_ = {1,1,1};
    int   grid_dim_ = 16;
    bool  grid_dirty_ = true;

    // ── Instanced rendering helpers ──
    void ExtractFrustumPlanes(const glm::mat4& vp);
    bool SphereInFrustum(Vec3 center, float radius) const;
    // ── Состояние привязки (snap) ──
    Vec3   snap_target_ = {0,0,0};
    bool   snap_active_ = false;
    bool   snap_was_active_last_frame_ = false;
    uint32_t snapped_segment_id_ = 0;

    // ── Визуализация консолидации ──
    std::vector<ConsolidationVisualEvent> consolidation_events_;
    double last_consolidation_cleanup_ = 0.0;

    // Кастомные 3D-рендереры
    std::unordered_map<std::string, SceneRenderFunc> scene_renderers_;
};
