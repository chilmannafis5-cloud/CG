#pragma once

#include "raylib.h"

class TraversalEnvironment;

// Presentation-only renderer for the courtyard. It owns its GPU resources and
// reads immutable environment description data; it never stores gameplay state.
class SceneRenderer {
public:
    SceneRenderer();
    ~SceneRenderer();

    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    void DrawBackground() const;
    void DrawWorld(const TraversalEnvironment& environment, const Camera3D& camera);
    void DrawAtmosphere() const;

private:
    Mesh cubeMesh_{};
    Material material_{};
    bool loaded_ = false;
};
