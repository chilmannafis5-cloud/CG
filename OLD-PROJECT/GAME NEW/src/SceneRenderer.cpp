#include "SceneRenderer.hpp"

#include <cmath>
#include <cstddef>

#include "MathSmoothing.hpp"
#include "TraversalEnvironment.hpp"

namespace {

constexpr Color kFogColor{104, 116, 130, 255};

Color FaceShade(Vector3 normal)
{
    if (normal.y > 0.5f) {
        return {255, 244, 220, 255};
    }
    if (normal.y < -0.5f) {
        return {72, 82, 100, 255};
    }
    if (normal.x < -0.5f) {
        return {205, 197, 184, 255};
    }
    if (normal.x > 0.5f) {
        return {166, 178, 194, 255};
    }
    if (normal.z < -0.5f) {
        return {150, 163, 180, 255};
    }
    return {178, 186, 198, 255};
}

Mesh MakeShadedCube()
{
    Mesh mesh{};
    mesh.vertexCount = 24;
    mesh.triangleCount = 12;
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * static_cast<int>(sizeof(float)))));
    mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 3 * static_cast<int>(sizeof(float)))));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(mesh.vertexCount * 4)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(mesh.triangleCount * 3 * static_cast<int>(sizeof(unsigned short)))));

    const Vector3 faceNormals[6]{
        {0.0f, 0.0f, 1.0f},
        {0.0f, 0.0f, -1.0f},
        {1.0f, 0.0f, 0.0f},
        {-1.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 0.0f},
        {0.0f, -1.0f, 0.0f}};
    const Vector3 faceVertices[6][4]{
        {{-0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}},
        {{0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}},
        {{0.5f, -0.5f, 0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f}, {0.5f, 0.5f, 0.5f}},
        {{-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f}, {-0.5f, 0.5f, -0.5f}},
        {{-0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, 0.5f}, {0.5f, 0.5f, -0.5f}, {-0.5f, 0.5f, -0.5f}},
        {{-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, 0.5f}}};

    for (int face = 0; face < 6; ++face) {
        const Color shade = FaceShade(faceNormals[face]);
        for (int vertex = 0; vertex < 4; ++vertex) {
            const int index = face * 4 + vertex;
            mesh.vertices[index * 3 + 0] = faceVertices[face][vertex].x;
            mesh.vertices[index * 3 + 1] = faceVertices[face][vertex].y;
            mesh.vertices[index * 3 + 2] = faceVertices[face][vertex].z;
            mesh.normals[index * 3 + 0] = faceNormals[face].x;
            mesh.normals[index * 3 + 1] = faceNormals[face].y;
            mesh.normals[index * 3 + 2] = faceNormals[face].z;
            mesh.colors[index * 4 + 0] = shade.r;
            mesh.colors[index * 4 + 1] = shade.g;
            mesh.colors[index * 4 + 2] = shade.b;
            mesh.colors[index * 4 + 3] = shade.a;
        }

        const int index = face * 6;
        const unsigned short base = static_cast<unsigned short>(face * 4);
        mesh.indices[index + 0] = base;
        mesh.indices[index + 1] = static_cast<unsigned short>(base + 1);
        mesh.indices[index + 2] = static_cast<unsigned short>(base + 2);
        mesh.indices[index + 3] = base;
        mesh.indices[index + 4] = static_cast<unsigned short>(base + 2);
        mesh.indices[index + 5] = static_cast<unsigned short>(base + 3);
    }

    return mesh;
}

Color StyleColor(SurfaceStyle style)
{
    switch (style) {
    case SurfaceStyle::SlateFloor:
        return {116, 120, 126, 255};
    case SurfaceStyle::SlateStep:
        return {132, 133, 134, 255};
    case SurfaceStyle::SlateWall:
        return {100, 104, 112, 255};
    case SurfaceStyle::DarkStone:
        return {72, 76, 84, 255};
    case SurfaceStyle::PaleStone:
        return {154, 151, 143, 255};
    case SurfaceStyle::Moss:
        return {66, 82, 63, 255};
    case SurfaceStyle::Timber:
        return {76, 58, 46, 255};
    case SurfaceStyle::Banner:
        return {94, 42, 45, 255};
    case SurfaceStyle::LanternGlow:
        return {232, 182, 102, 255};
    case SurfaceStyle::StoneStain:
        return {58, 64, 72, 255};
    case SurfaceStyle::Water:
        return {48, 62, 76, 255};
    case SurfaceStyle::DistantStone:
        return {64, 72, 86, 255};
    }
    return MAGENTA;
}

Color ScaleColor(Color color, float scale)
{
    return {
        static_cast<unsigned char>(math::Clamp(static_cast<float>(color.r) * scale, 0.0f, 255.0f)),
        static_cast<unsigned char>(math::Clamp(static_cast<float>(color.g) * scale, 0.0f, 255.0f)),
        static_cast<unsigned char>(math::Clamp(static_cast<float>(color.b) * scale, 0.0f, 255.0f)),
        color.a};
}

Color MixColor(Color from, Color to, float t)
{
    const float amount = math::Saturate(t);
    return {
        static_cast<unsigned char>(math::Lerp(static_cast<float>(from.r), static_cast<float>(to.r), amount)),
        static_cast<unsigned char>(math::Lerp(static_cast<float>(from.g), static_cast<float>(to.g), amount)),
        static_cast<unsigned char>(math::Lerp(static_cast<float>(from.b), static_cast<float>(to.b), amount)),
        static_cast<unsigned char>(math::Lerp(static_cast<float>(from.a), static_cast<float>(to.a), amount))};
}

float VisualVariation(Vector3 center, SurfaceStyle style)
{
    if (style == SurfaceStyle::LanternGlow) {
        return 1.0f;
    }
    const float noise = std::sin(center.x * 12.9898f + center.z * 78.233f + center.y * 37.719f) * 43758.5453f;
    const float fraction = noise - std::floor(noise);
    return 0.92f + fraction * 0.10f;
}

Color ApplyAtmosphericFog(Color color, Vector3 worldPosition, const Camera3D& camera)
{
    const float distance = Vector3Distance(camera.position, worldPosition);
    const float height = math::Max(worldPosition.y, 0.0f);
    const float mistDensity = 0.014f + 0.018f * std::exp(-height * 0.60f);
    const float fog = 1.0f - std::exp(-mistDensity * math::Max(distance - 3.0f, 0.0f));
    return MixColor(color, kFogColor, math::Clamp(fog, 0.0f, 0.74f));
}

} // namespace

SceneRenderer::SceneRenderer()
{
    cubeMesh_ = MakeShadedCube();
    UploadMesh(&cubeMesh_, false);
    material_ = LoadMaterialDefault();
    loaded_ = true;
}

SceneRenderer::~SceneRenderer()
{
    if (!loaded_) {
        return;
    }
    UnloadMesh(cubeMesh_);
    UnloadMaterial(material_);
}

void SceneRenderer::DrawBackground() const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int horizon = static_cast<int>(static_cast<float>(height) * 0.60f);

    DrawRectangleGradientV(0, 0, width, height,
                           {38, 47, 62, 255},
                           {126, 117, 102, 255});

    const int sunX = static_cast<int>(static_cast<float>(width) * 0.72f);
    const int sunY = static_cast<int>(static_cast<float>(height) * 0.31f);
    DrawCircleGradient({static_cast<float>(sunX), static_cast<float>(sunY)},
                       static_cast<float>(height) * 0.42f,
                       Fade({235, 203, 154, 255}, 0.30f),
                       BLANK);
    DrawCircle(sunX, sunY, static_cast<float>(height) * 0.032f, Fade({244, 219, 177, 255}, 0.65f));

    DrawRectangleGradientV(0, horizon, width, height - horizon,
                           Fade({84, 95, 110, 255}, 0.30f),
                           Fade({43, 51, 63, 255}, 0.55f));
}

void SceneRenderer::DrawWorld(const TraversalEnvironment& environment, const Camera3D& camera)
{
    const std::size_t count = environment.VisualCount();
    const VisualBox* visuals = environment.VisualData();

    for (std::size_t i = 0; i < count; ++i) {
        const VisualBox& visual = visuals[i];
        Color color = StyleColor(visual.style);
        color = ScaleColor(color, VisualVariation(visual.center, visual.style));
        color = ApplyAtmosphericFog(color, visual.center, camera);

        material_.maps[MATERIAL_MAP_DIFFUSE].color = color;

        const Matrix transform = MatrixMultiply(
            MatrixScale(visual.size.x, visual.size.y, visual.size.z),
            MatrixMultiply(
                MatrixRotateXYZ(visual.rotation),
                MatrixTranslate(visual.center.x, visual.center.y, visual.center.z)));

        DrawMesh(cubeMesh_, material_, transform);
    }
}

void SceneRenderer::DrawAtmosphere() const
{
    const int width = GetScreenWidth();
    const int height = GetScreenHeight();
    const int band = math::Max(1, height / 5);

    DrawRectangleGradientV(0, 0, width, band,
                           Fade({12, 17, 24, 255}, 0.30f),
                           BLANK);
    DrawRectangleGradientV(0, height - band, width, band,
                           BLANK,
                           Fade({10, 15, 22, 255}, 0.34f));
    DrawRectangleGradientH(0, 0, width / 8, height,
                           Fade({12, 17, 24, 255}, 0.22f),
                           BLANK);
    DrawRectangleGradientH(width - width / 8, 0, width / 8, height,
                           BLANK,
                           Fade({12, 17, 24, 255}, 0.22f));
}
