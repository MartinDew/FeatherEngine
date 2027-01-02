module feather.resources;

import std;

namespace feather {

bool TextureFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "png" || extension == "jpg" || extension == "jpeg" || extension == "tga" || extension == "bmp";
}

std::expected<Ref<Resource>, String> TextureFormatLoader::instantiate(const String& path) {
	auto texture = make_ref<Texture>();
	texture->set_path(path);
	return texture;
}

std::expected<void, String> TextureFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	return std::unexpected(String("Image loading is not implemented"));
}

} // namespace feather
