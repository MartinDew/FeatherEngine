module feather.resources;

import std;

namespace feather {

bool TextureFormatLoader::recognize_extension(std::string_view extension) const {
	return extension == "png" || extension == "jpg" || extension == "jpeg" || extension == "tga" || extension == "bmp";
}

Ref<Resource> TextureFormatLoader::instantiate(const String& path) {
	auto texture = make_ref<Texture>();
	texture->set_path(path);
	return texture;
}

bool TextureFormatLoader::load(const Ref<Resource>& resource, const String& path) {
	std::println(std::cerr, "TextureFormatLoader: Image loading is not implemented: {}", path);
	return false;
}

} // namespace feather
