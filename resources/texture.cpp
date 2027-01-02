module;

#include "stb_image_implementation.h"

module feather.resources;

import std.compat;

namespace feather {

bool Texture::load_from_file() {
	_pixel_data.clear();
	_width = 0;
	_height = 0;
	_format = TextureFormat::RGBA8_UNORM;
	_is_loaded = false;

	if (get_path().empty()) {
		std::println(std::cerr, "Texture: Can't load a texture that has no path");
		return false;
	}

	const auto file = FileSystem::get()->read_bytes(get_path());
	if (!file) {
		std::println(std::cerr, "Texture: The file can't be read: {}", get_path());
		return false;
	}
	// stb_image takes the length as an int.
	if (!std::in_range<int>(file->size())) {
		std::println(std::cerr, "Texture: The file is too large: {}", get_path());
		return false;
	}

	int width = 0;
	int height = 0;
	int file_channels = 0;
	stbi_uc* pixels = stbi_load_from_memory(
			reinterpret_cast<const stbi_uc*>(file->data()),
			static_cast<int>(file->size()),
			&width,
			&height,
			&file_channels,
			STBI_rgb_alpha
	);
	if (!pixels) {
		std::println(std::cerr, "Texture: The image can't be decoded ({}): {}", stbi_failure_reason(), get_path());
		return false;
	}

	const size_t size = static_cast<size_t>(width) * static_cast<size_t>(height) * get_bytes_per_pixel(_format);
	_pixel_data.assign(pixels, pixels + size);
	stbi_image_free(pixels);

	_width = static_cast<uint32_t>(width);
	_height = static_cast<uint32_t>(height);
	_is_loaded = true;
	return true;
}

void Texture::set_data(
		const std::string& path,
		const std::vector<uint8_t>& data,
		uint32_t width,
		uint32_t height,
		TextureFormat format
) {
	_pixel_data = data;
	_width = width;
	_height = height;
	_format = format;
	_is_loaded = true;
	set_path(path);
}

uint32_t Texture::get_bytes_per_pixel(TextureFormat format) {
	switch (format) {
	case TextureFormat::R8_UNORM:
		return 1;
	case TextureFormat::RG8_UNORM:
		return 2;
	case TextureFormat::RGBA8_UNORM:
	case TextureFormat::RGBA8_SRGB:
		return 4;
	case TextureFormat::R16_FLOAT:
		return 2;
	case TextureFormat::RG16_FLOAT:
		return 4;
	case TextureFormat::RGBA16_FLOAT:
		return 8;
	case TextureFormat::R32_FLOAT:
		return 4;
	case TextureFormat::RG32_FLOAT:
		return 8;
	case TextureFormat::RGBA32_FLOAT:
		return 16;
	default:
		return 0;
	}
}

} //namespace feather
