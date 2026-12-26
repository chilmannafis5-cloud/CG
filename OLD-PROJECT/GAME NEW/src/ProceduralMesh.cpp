#include "ProceduralMesh.hpp"

#include <cmath>
#include <cstring>
#include <vector>

#include "MathSmoothing.hpp"
#include "raymath.h"

namespace {

Vector3 FaceNormal(Vector3 a, Vector3 b, Vector3 c)
{
    return Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a));
}

Color BakeShade(Vector3 normal)
{
    const float top = math::Max(normal.y, 0.0f);
    const float bottom = math::Max(-normal.y, 0.0f);
    const float rim = std::sqrt(math::Max(0.0f, 1.0f - normal.y * normal.y));
    const float key = math::Max(0.0f, Vector3DotProduct(normal, {-0.35f, 0.55f, 0.76f}));

    float light = 0.56f + 0.26f * top + 0.11f * rim + 0.06f * key - 0.09f * bottom;
    light = math::Clamp(light, 0.34f, 1.0f);

    const float warm = 1.0f + 0.04f * top;
    const float cool = 1.0f - 0.04f * top;
    return {
        static_cast<unsigned char>(math::Clamp(light * warm, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(light * 255.0f),
        static_cast<unsigned char>(math::Clamp(light * cool, 0.0f, 1.0f) * 255.0f),
        255};
}

} // namespace

void ProceduralMeshBuilder::Clear()
{
    positions_.clear();
    indices_.clear();
}

std::uint16_t ProceduralMeshBuilder::AppendVertex(Vector3 position)
{
    const std::uint16_t index = static_cast<std::uint16_t>(positions_.size() / 3);
    positions_.push_back(position.x);
    positions_.push_back(position.y);
    positions_.push_back(position.z);
    return index;
}

void ProceduralMeshBuilder::AppendTriangle(std::uint16_t a, std::uint16_t b, std::uint16_t c)
{
    indices_.push_back(a);
    indices_.push_back(b);
    indices_.push_back(c);
}

bool ProceduralMeshBuilder::CanAppend(std::size_t vertexCount) const
{
    return positions_.size() / 3 + vertexCount <= kMaxVertices;
}

void ProceduralMeshBuilder::AppendLoft(const LoftSection* sections,
                                       std::size_t sectionCount,
                                       int segments,
                                       bool capBottom,
                                       bool capTop)
{
    if (sections == nullptr || sectionCount < 2 || segments < 3) {
        return;
    }

    const std::size_t segmentCount = static_cast<std::size_t>(segments);
    const std::size_t capVertices = (capBottom ? segmentCount + 1 : 0) + (capTop ? segmentCount + 1 : 0);
    if (!CanAppend(sectionCount * segmentCount + capVertices)) {
        return;
    }

    const std::uint16_t ringBase = static_cast<std::uint16_t>(positions_.size() / 3);

    for (std::size_t sectionIndex = 0; sectionIndex < sectionCount; ++sectionIndex) {
        const LoftSection& section = sections[sectionIndex];
        const float radiusX = math::Max(section.radiusX, 1.0e-4f);
        const float radiusZ = math::Max(section.radiusZ, 1.0e-4f);
        for (int segment = 0; segment < segments; ++segment) {
            const float angle = math::kTwoPi * static_cast<float>(segment) / static_cast<float>(segments);
            AppendVertex({
                section.offsetX + std::cos(angle) * radiusX,
                section.y,
                section.offsetZ + std::sin(angle) * radiusZ});
        }
    }

    for (std::size_t sectionIndex = 0; sectionIndex + 1 < sectionCount; ++sectionIndex) {
        const std::uint16_t lowerBase = static_cast<std::uint16_t>(
            ringBase + sectionIndex * segmentCount);
        const std::uint16_t upperBase = static_cast<std::uint16_t>(
            ringBase + (sectionIndex + 1) * segmentCount);
        for (int segment = 0; segment < segments; ++segment) {
            const std::uint16_t next = static_cast<std::uint16_t>((segment + 1) % segments);
            const std::uint16_t lower0 = static_cast<std::uint16_t>(lowerBase + segment);
            const std::uint16_t lower1 = static_cast<std::uint16_t>(lowerBase + next);
            const std::uint16_t upper0 = static_cast<std::uint16_t>(upperBase + segment);
            const std::uint16_t upper1 = static_cast<std::uint16_t>(upperBase + next);

            AppendTriangle(lower0, upper0, lower1);
            AppendTriangle(lower1, upper0, upper1);
        }
    }

    if (capBottom) {
        const LoftSection& section = sections[0];
        const std::uint16_t center = AppendVertex({section.offsetX, section.y, section.offsetZ});
        const std::uint16_t capBase = static_cast<std::uint16_t>(positions_.size() / 3);
        for (int segment = 0; segment < segments; ++segment) {
            const float angle = math::kTwoPi * static_cast<float>(segment) / static_cast<float>(segments);
            AppendVertex({
                section.offsetX + std::cos(angle) * math::Max(section.radiusX, 1.0e-4f),
                section.y,
                section.offsetZ + std::sin(angle) * math::Max(section.radiusZ, 1.0e-4f)});
        }
        for (int segment = 0; segment < segments; ++segment) {
            const std::uint16_t next = static_cast<std::uint16_t>((segment + 1) % segments);
            AppendTriangle(center,
                           static_cast<std::uint16_t>(capBase + segment),
                           static_cast<std::uint16_t>(capBase + next));
        }
    }

    if (capTop) {
        const LoftSection& section = sections[sectionCount - 1];
        const std::uint16_t center = AppendVertex({section.offsetX, section.y, section.offsetZ});
        const std::uint16_t capBase = static_cast<std::uint16_t>(positions_.size() / 3);
        for (int segment = 0; segment < segments; ++segment) {
            const float angle = math::kTwoPi * static_cast<float>(segment) / static_cast<float>(segments);
            AppendVertex({
                section.offsetX + std::cos(angle) * math::Max(section.radiusX, 1.0e-4f),
                section.y,
                section.offsetZ + std::sin(angle) * math::Max(section.radiusZ, 1.0e-4f)});
        }
        for (int segment = 0; segment < segments; ++segment) {
            const std::uint16_t next = static_cast<std::uint16_t>((segment + 1) % segments);
            AppendTriangle(center,
                           static_cast<std::uint16_t>(capBase + next),
                           static_cast<std::uint16_t>(capBase + segment));
        }
    }
}

void ProceduralMeshBuilder::AppendEllipsoid(Vector3 center, Vector3 radii, int rings, int slices)
{
    const int ringCount = math::Max(rings, 2);
    const int sliceCount = math::Max(slices, 3);
    const std::size_t vertexCount = static_cast<std::size_t>(ringCount - 1)
        * static_cast<std::size_t>(sliceCount) + 2;
    if (!CanAppend(vertexCount)) {
        return;
    }

    const float radiusX = math::Max(radii.x, 1.0e-4f);
    const float radiusY = math::Max(radii.y, 1.0e-4f);
    const float radiusZ = math::Max(radii.z, 1.0e-4f);

    const std::uint16_t bottomPole = AppendVertex({center.x, center.y - radiusY, center.z});
    const std::uint16_t firstRing = static_cast<std::uint16_t>(positions_.size() / 3);

    for (int ring = 1; ring < ringCount; ++ring) {
        const float latitude = -math::kPi * 0.5f + math::kPi * static_cast<float>(ring) / static_cast<float>(ringCount);
        const float ringRadius = std::cos(latitude);
        const float y = std::sin(latitude) * radiusY;
        for (int slice = 0; slice < sliceCount; ++slice) {
            const float angle = math::kTwoPi * static_cast<float>(slice) / static_cast<float>(sliceCount);
            AppendVertex({
                center.x + std::cos(angle) * ringRadius * radiusX,
                center.y + y,
                center.z + std::sin(angle) * ringRadius * radiusZ});
        }
    }

    const std::uint16_t topPole = AppendVertex({center.x, center.y + radiusY, center.z});

    for (int slice = 0; slice < sliceCount; ++slice) {
        const std::uint16_t next = static_cast<std::uint16_t>((slice + 1) % sliceCount);
        AppendTriangle(bottomPole,
                       static_cast<std::uint16_t>(firstRing + slice),
                       static_cast<std::uint16_t>(firstRing + next));
    }

    for (int ring = 0; ring + 2 < ringCount; ++ring) {
        const std::uint16_t lowerBase = static_cast<std::uint16_t>(firstRing + ring * sliceCount);
        const std::uint16_t upperBase = static_cast<std::uint16_t>(firstRing + (ring + 1) * sliceCount);
        for (int slice = 0; slice < sliceCount; ++slice) {
            const std::uint16_t next = static_cast<std::uint16_t>((slice + 1) % sliceCount);
            const std::uint16_t lower0 = static_cast<std::uint16_t>(lowerBase + slice);
            const std::uint16_t lower1 = static_cast<std::uint16_t>(lowerBase + next);
            const std::uint16_t upper0 = static_cast<std::uint16_t>(upperBase + slice);
            const std::uint16_t upper1 = static_cast<std::uint16_t>(upperBase + next);
            AppendTriangle(lower0, upper0, lower1);
            AppendTriangle(lower1, upper0, upper1);
        }
    }

    const std::uint16_t lastRing = static_cast<std::uint16_t>(firstRing + (ringCount - 2) * sliceCount);
    for (int slice = 0; slice < sliceCount; ++slice) {
        const std::uint16_t next = static_cast<std::uint16_t>((slice + 1) % sliceCount);
        AppendTriangle(topPole,
                       static_cast<std::uint16_t>(lastRing + next),
                       static_cast<std::uint16_t>(lastRing + slice));
    }
}

Mesh ProceduralMeshBuilder::Build() const
{
    Mesh mesh{};
    if (positions_.empty() || indices_.empty() || positions_.size() / 3 > kMaxVertices) {
        return mesh;
    }

    const int vertexCount = static_cast<int>(positions_.size() / 3);
    const int triangleCount = static_cast<int>(indices_.size() / 3);

    std::vector<Vector3> accumulatedNormals(static_cast<std::size_t>(vertexCount), Vector3{0.0f, 0.0f, 0.0f});
    for (std::size_t i = 0; i + 2 < indices_.size(); i += 3) {
        const std::uint16_t ia = indices_[i];
        const std::uint16_t ib = indices_[i + 1];
        const std::uint16_t ic = indices_[i + 2];
        const Vector3 a{positions_[static_cast<std::size_t>(ia) * 3],
                        positions_[static_cast<std::size_t>(ia) * 3 + 1],
                        positions_[static_cast<std::size_t>(ia) * 3 + 2]};
        const Vector3 b{positions_[static_cast<std::size_t>(ib) * 3],
                        positions_[static_cast<std::size_t>(ib) * 3 + 1],
                        positions_[static_cast<std::size_t>(ib) * 3 + 2]};
        const Vector3 c{positions_[static_cast<std::size_t>(ic) * 3],
                        positions_[static_cast<std::size_t>(ic) * 3 + 1],
                        positions_[static_cast<std::size_t>(ic) * 3 + 2]};
        const Vector3 normal = FaceNormal(a, b, c);
        accumulatedNormals[ia] = Vector3Add(accumulatedNormals[ia], normal);
        accumulatedNormals[ib] = Vector3Add(accumulatedNormals[ib], normal);
        accumulatedNormals[ic] = Vector3Add(accumulatedNormals[ic], normal);
    }

    mesh.vertexCount = vertexCount;
    mesh.triangleCount = triangleCount;
    mesh.vertices = static_cast<float*>(MemAlloc(static_cast<unsigned int>(positions_.size() * sizeof(float))));
    mesh.normals = static_cast<float*>(MemAlloc(static_cast<unsigned int>(positions_.size() * sizeof(float))));
    mesh.colors = static_cast<unsigned char*>(MemAlloc(static_cast<unsigned int>(positions_.size() / 3 * 4)));
    mesh.indices = static_cast<unsigned short*>(MemAlloc(static_cast<unsigned int>(indices_.size() * sizeof(std::uint16_t))));

    std::memcpy(mesh.vertices, positions_.data(), positions_.size() * sizeof(float));
    std::memcpy(mesh.indices, indices_.data(), indices_.size() * sizeof(std::uint16_t));

    for (std::size_t i = 0; i < static_cast<std::size_t>(vertexCount); ++i) {
        const Vector3 normal = math::SafeNormalize(accumulatedNormals[i], {0.0f, 1.0f, 0.0f});
        mesh.normals[i * 3 + 0] = normal.x;
        mesh.normals[i * 3 + 1] = normal.y;
        mesh.normals[i * 3 + 2] = normal.z;

        const Color shade = BakeShade(normal);
        mesh.colors[i * 4 + 0] = shade.r;
        mesh.colors[i * 4 + 1] = shade.g;
        mesh.colors[i * 4 + 2] = shade.b;
        mesh.colors[i * 4 + 3] = shade.a;
    }

    return mesh;
}
