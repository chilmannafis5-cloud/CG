#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "raylib.h"

// One elliptical cross-section of a lofted surface. Sections must be ordered by
// increasing Y. Radii are clamped to a tiny positive value by the builder.
struct LoftSection {
    float y = 0.0f;
    float radiusX = 1.0f;
    float radiusZ = 1.0f;
    float offsetX = 0.0f;
    float offsetZ = 0.0f;
};

// Reusable indexed-mesh builder for procedural presentation geometry. It
// generates positions and topology, then computes smooth vertex normals and
// baked hemisphere shading at Build() time. The resulting raylib Mesh owns its
// arrays through raylib's allocator.
class ProceduralMeshBuilder {
public:
    ProceduralMeshBuilder() = default;

    void Clear();

    void AppendLoft(const LoftSection* sections,
                    std::size_t sectionCount,
                    int segments,
                    bool capBottom,
                    bool capTop);

    void AppendEllipsoid(Vector3 center, Vector3 radii, int rings, int slices);

    Mesh Build() const;

private:
    static constexpr std::size_t kMaxVertices = 65535;

    std::uint16_t AppendVertex(Vector3 position);
    void AppendTriangle(std::uint16_t a, std::uint16_t b, std::uint16_t c);
    bool CanAppend(std::size_t vertexCount) const;

    std::vector<float> positions_;
    std::vector<std::uint16_t> indices_;
};
