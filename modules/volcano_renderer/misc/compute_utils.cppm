export module feather.volcano_renderer:compute_utils;

import std;
import :base_types;

export namespace feather
{

inline std::array<u32, 3> get_dispatch_from_texture_size(std::array<u32, 3> dimensions, std::array<u32, 3> threadCounts) {
	auto [x, y, z] = threadCounts;
	auto [w, h, d] = dimensions;
	return {
		std::max(1u, (w + (x - 1)) / x),
		std::max(1u, (h + (y - 1)) / y),
		std::max(1u, (d + (z - 1)) / z),
	};
}

}