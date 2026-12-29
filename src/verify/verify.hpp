#pragma once

#include <string>

// ---------------------------------------------------------------------------
// Verification harness entry points (True 3D Witness TPP + headless sim).
// ---------------------------------------------------------------------------

int runSmoke();
int runCapture(const std::string& dir);
int runSoak(int days);
int runProbeCameraIndependence();
int runProofSliceTest();
int runProbeWitness();
