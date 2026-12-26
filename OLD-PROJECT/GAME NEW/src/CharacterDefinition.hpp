#pragma once

// Structured, rendering-independent body parameters. A future character editor
// can modify these values and rebuild the procedural body without touching
// animation, camera, or gameplay code.
struct BodyProportions {
    // Head scale is a mesh-only parameter (no joint moves), tuned to ~6.4 heads
    // tall from the proportion audit - a stylized but cohesive silhouette.
    float headScale = 0.90f;
    float neckLength = 1.0f;
    float shoulderWidth = 0.94f;
    float chestWidth = 1.06f;
    float chestDepth = 1.12f;
    float waistWidth = 1.10f;
    float pelvisWidth = 1.04f;
    float armLength = 1.0f;
    float armThickness = 1.04f;
    float legLength = 1.0f;
    float legThickness = 1.06f;
    float handScale = 1.0f;
    float footScale = 1.0f;
    float jointScale = 1.0f;
};

// Topology controls. These deliberately trade triangle count for smoother
// silhouettes and more readable articulation.
struct MeshQuality {
    int limbSegments = 20;
    int torsoSegments = 24;
    int clothSegments = 12;
    int sphereRings = 18;
    int sphereSlices = 26;
    int bootSegments = 16;
    int shadowSegments = 28;
};

struct CharacterDefinition {
    BodyProportions proportions{};
    MeshQuality quality{};
};

// Rest-pose silhouette measurements for the laboratory's proportion review.
// Joint positions come from the rest layout (translations only; rest rotations
// are ignored), mesh extents from each part's mesh scale. Units are meters.
struct CharacterProportionAudit {
    float standingHeight = 0.0f; // ground to head-mesh top
    float headHeight = 0.0f;     // head mesh vertical extent
    float headsTall = 0.0f;      // standingHeight / headHeight
    float shoulderSpan = 0.0f;   // outer deltoid to outer deltoid
    float hipSpan = 0.0f;        // outer thigh to outer thigh
    float shoulderHipRatio = 0.0f;
    float legLength = 0.0f;      // hip joint to ankle joint
    float legHeightRatio = 0.0f; // legLength / standingHeight
    float armSpan = 0.0f;        // hands extended sideways, hand to hand
    float armHeightRatio = 0.0f; // armSpan / standingHeight
};
