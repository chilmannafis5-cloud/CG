#pragma once

namespace re::witness {

// Interactive Candidate A True 3D Witness TPP entry point.
// When startAtProofSlice is false (default launch), boots to the Title screen
// and starts a normal run on Mid terrace inside the full 3-tier compound.
// When true (--witness-slice), launches directly into the Dusk Proof Slice.
int runWitnessInteractive(bool startAtProofSlice = false);

}  // namespace re::witness
