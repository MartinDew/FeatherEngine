export module feather.framework:sid;

import std.compat;

export namespace feather {

// Handle a server gives out for data it owns. Only valid while the engine runs; an asset is identified by its RID.
struct FEATHER_FRAMEWORK_API SID {
	size_t id { 0 };

	static constexpr SID invalid() { return SID { 0 }; }
	[[nodiscard]] bool is_valid() const;
	bool operator==(const SID&) const = default;
	inline bool operator<(const SID& o) const { return id < o.id; }
};

} // namespace feather

// Hash support for use in unordered_map/set
namespace std {
template <>
struct FEATHER_FRAMEWORK_API hash<feather::SID> {
	inline size_t operator()(const feather::SID& r) const noexcept { return r.id; }
};
} //namespace std
