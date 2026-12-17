export module feather.framework:resource_uid;

import std.compat;

export namespace feather {

struct FEATHER_FRAMEWORK_API ResourceUID {
	size_t id { 0 };

	static constexpr ResourceUID invalid() { return ResourceUID { 0 }; }
	[[nodiscard]] bool is_valid() const;
	bool operator==(const ResourceUID&) const = default;
	inline bool operator<(const ResourceUID& o) const { return id < o.id; }
};

} // namespace feather

// Hash support for use in unordered_map/set
namespace std {
template <>
struct FEATHER_FRAMEWORK_API hash<feather::ResourceUID> {
	inline size_t operator()(const feather::ResourceUID& r) const noexcept { return r.id; }
};
} //namespace std
