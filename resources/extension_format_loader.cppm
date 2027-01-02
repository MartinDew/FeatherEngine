module;

#include <framework/reflection_macros.h>
#ifndef FEATHER_REFLECTION_PARSER
#include "extension_format_loader.gen.h"
#endif

export module feather.resources:extension_format_loader;

import std;
import feather.framework;
import :resource_format_loader;
import feather.reflection;

export namespace feather {

class FEATHER_RESOURCES_API ExtensionFormatLoader : public ResourceFormatLoader {
	FCLASS();

protected:
	std::expected<Ref<Resource>, String> instantiate(const String& path) override;
	std::expected<void, String> load(const Ref<Resource>& resource, const String& path) override;
	inline bool requires_immediate_load() const override { return true; }

public:
	bool recognize_extension(std::string_view extension) const override;
};

} // namespace feather
