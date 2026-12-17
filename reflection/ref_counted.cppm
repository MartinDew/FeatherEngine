export module feather.reflection:ref_counted;

import std.compat;
import feather.framework;
import :reflected;
import :reflection_utils;

export namespace feather {

// Object freed when its last Ref (or owning Variant) lets go. The count starts at 0 and only a Ref raises it from
// there, so an object never wrapped in one (a stack instance) is never deleted.
class FEATHER_REFLECTION_API RefCounted : public Reflected {
	friend class ClassDB;
	template <class>
	friend struct FType;
	struct _class_type {};

	std::atomic<uint32_t> _refs { 0 };

protected:
	// Called when the last reference goes. Frees the object; a class whose memory must be released by the module that
	// created it overrides this.
	virtual void _destroy_self() noexcept;

	RefCounted() = default;
	// A copy is a new object with its own count.
	RefCounted(const RefCounted&) : Reflected(), _refs { 0 } {}
	RefCounted& operator=(const RefCounted&) { return *this; }

public:
	using Type = RefCounted;
	using Super = Reflected;

	constexpr static StaticString get_class_static() { return "RefCounted"_ss; }
	constexpr static StaticString get_parent_name() { return "Reflected"_ss; }
	inline bool is_of_type(StaticString type_name) const override {
		return get_class_static() == type_name || Super::is_of_type(type_name);
	}
	inline StaticString get_class_name() override { return get_class_static(); }
	inline bool is_ref_counted() const override { return true; }

	void reference() noexcept;
	// Fails once the count has reached 0, so a lookup never revives an object already being destroyed.
	bool try_reference() noexcept;
	// Deletes the object when this was the last reference.
	void unreference() noexcept;
	inline uint32_t get_reference_count() const noexcept { return _refs.load(std::memory_order_relaxed); }
};

// Intrusive owning pointer to a RefCounted. T must be complete where a Ref<T> is copied or destroyed.
template <class T>
class Ref {
	template <class>
	friend class Ref;

	T* _ptr = nullptr;

	struct Adopt {};
	Ref(T* ptr, Adopt) : _ptr { ptr } {}

	void _release() noexcept {
		if (_ptr) {
			static_cast<RefCounted*>(_ptr)->unreference();
			_ptr = nullptr;
		}
	}

public:
	using element_type = T;

	constexpr Ref() = default;
	constexpr Ref(std::nullptr_t) {}
	explicit Ref(T* ptr) : _ptr { ptr } {
		if (_ptr)
			static_cast<RefCounted*>(_ptr)->reference();
	}
	Ref(const Ref& other) : Ref(other._ptr) {}
	Ref(Ref&& other) noexcept : _ptr { std::exchange(other._ptr, nullptr) } {}
	template <std::derived_from<T> U>
	Ref(const Ref<U>& other) : Ref(static_cast<T*>(other._ptr)) {}
	template <std::derived_from<T> U>
	Ref(Ref<U>&& other) noexcept : _ptr { static_cast<T*>(std::exchange(other._ptr, nullptr)) } {}
	~Ref() { _release(); }

	Ref& operator=(const Ref& other) {
		// Reference first, so assigning a Ref its own object never drops the last count.
		Ref copy { other };
		std::swap(_ptr, copy._ptr);
		return *this;
	}
	Ref& operator=(Ref&& other) noexcept {
		if (this != &other) {
			_release();
			_ptr = std::exchange(other._ptr, nullptr);
		}
		return *this;
	}
	Ref& operator=(std::nullptr_t) {
		_release();
		return *this;
	}

	inline T* get() const { return _ptr; }
	inline T* operator->() const { return _ptr; }
	inline T& operator*() const { return *_ptr; }
	inline explicit operator bool() const { return _ptr != nullptr; }
	inline bool is_valid() const { return _ptr != nullptr; }

	void reset() { _release(); }

	// Takes over a reference the caller already holds (a successful try_reference).
	static Ref adopt(T* ptr) { return Ref(ptr, Adopt {}); }

	// Null when the object isn't a U.
	template <class U>
	Ref<U> ref_cast() const {
		return Ref<U>(object_cast<U>(_ptr));
	}

	template <class U>
	inline bool operator==(const Ref<U>& other) const {
		return _ptr == other.get();
	}
	inline bool operator==(std::nullptr_t) const { return _ptr == nullptr; }
};

template <class T, class... TArgs>
Ref<T> make_ref(TArgs&&... args) {
	return Ref<T>(new T(std::forward<TArgs>(args)...));
}

// A Ref<T> as Variant sees it: an object.
template <class T>
constexpr bool is_ref = false;
template <class T>
constexpr bool is_ref<Ref<T>> = true;

} // namespace feather

namespace std {
template <class T>
struct hash<feather::Ref<T>> {
	inline size_t operator()(const feather::Ref<T>& ref) const noexcept { return std::hash<T*> {}(ref.get()); }
};
} // namespace std

namespace feather {

template <>
struct FType<RefCounted> {
	using type = RefCounted;
	using parent = Reflected;
	static constexpr StaticString name = "RefCounted"_ss;
	static constexpr StaticString parent_name = "Reflected"_ss;
	static constexpr auto properties = std::tuple {};
	static constexpr auto methods = std::tuple {};
};

} // namespace feather
