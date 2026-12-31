#pragma once

VEX_STATIC_SAMPLER(LinearSampler, 0);
VEX_STATIC_SAMPLER(PointSampler, 1);
VEX_STATIC_COMPARISON_SAMPLER(ShadowSampler, 2);

#ifdef COMPUTE_SAMPLER
#define SAMPLE(tex, sampler, coord) tex.SampleLevel(sampler, coord, 0)
#else
#define SAMPLE(tex, sampler, coord) tex.Sample(sampler, coord)
#endif