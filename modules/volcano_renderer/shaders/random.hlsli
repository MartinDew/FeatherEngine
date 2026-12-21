#pragma once

// Taken from https://github.com/SaschaWillems/Vulkan-glTF-PBR/blob/master/data/shaders/genbrdflut.frag
// Based on http://holger.dammertz.org/stuff/notes_HammersleyOnHemisphere.html
float2 Hammersley(uint i, uint N)
{
    uint bits = (i << 16u) | (i >> 16u);
    bits = ((bits & 0x55555555u) << 1u) | ((bits & ~0x55555555u) >> 1u);
    bits = ((bits & 0x33333333u) << 2u) | ((bits & ~0x33333333u) >> 2u);
    bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & ~0x0F0F0F0Fu) >> 4u);
    bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & ~0x00FF00FFu) >> 8u);
    float rdi = float(bits) * 2.3283064365386963e-10;
    return float2(float(i) /float(N), rdi);
}