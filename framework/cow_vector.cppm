export module feather.framework:cow_vector;

import std.compat;
import :assert;

namespace feather {

// One allocation holds a header followed by the elements. The header sits directly before them and
// does not depend on T, so copying and destroying a CowVector work where T is incomplete.
struct CowHeader {
	std::atomic<size_t> refs;
	size_t capacity;
	// Destroys the elements and frees the allocation.
	void (*destroy)(void* data, size_t size) noexcept;
};

inline CowHeader& cow_vector_header(const void* data) noexcept {
	auto* bytes = static_cast<std::byte*>(const_cast<void*>(data));
	return *std::launder(reinterpret_cast<CowHeader*>(bytes - sizeof(CowHeader)));
}

// Distance from the start of the allocation to the first element.
template <class T>
constexpr size_t cow_vector_offset() {
	size_t align = std::max(alignof(T), alignof(std::max_align_t));
	return (sizeof(CowHeader) + align - 1) / align * align;
}

// The most elements whose allocation, header included, has a size a pointer difference can express.
template <class T>
constexpr size_t cow_vector_max_size() {
	return (std::numeric_limits<ptrdiff_t>::max() - cow_vector_offset<T>()) / sizeof(T);
}

// Buffers go through the global operator new so every binary frees them on the heap that allocated them.
template <class T>
void cow_vector_free(T* data) noexcept {
	void* block = reinterpret_cast<std::byte*>(data) - cow_vector_offset<T>();
	if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
		::operator delete(block, std::align_val_t(alignof(T)));
	}
	else {
		::operator delete(block);
	}
}

template <class T>
void cow_vector_destroy(void* data, size_t size) noexcept {
	std::destroy_n(static_cast<T*>(data), size);
	cow_vector_free(static_cast<T*>(data));
}

template <class T>
T* cow_vector_allocate(size_t count) {
	// Checked in every build mode, since a wrapped size would succeed with a buffer that is too small.
	if (count > cow_vector_max_size<T>()) [[unlikely]] {
		std::terminate();
	}
	size_t bytes = cow_vector_offset<T>() + sizeof(T) * count;
	void* block;
	if constexpr (alignof(T) > __STDCPP_DEFAULT_NEW_ALIGNMENT__) {
		block = ::operator new(bytes, std::align_val_t(alignof(T)));
	}
	else {
		block = ::operator new(bytes);
	}
	std::byte* data = static_cast<std::byte*>(block) + cow_vector_offset<T>();
	new (data - sizeof(CowHeader)) CowHeader { 1, count, &cow_vector_destroy<T> };
	return reinterpret_cast<T*>(data);
}

} // namespace feather

export namespace feather {

template <class T>
class CowVector {
private:
	// Every owner of a shared buffer has the same size, because changing it requires sole ownership.
	T* _data = nullptr;
	size_t _size = 0;

	// Acquire pairs with the release in _release, so a sole owner sees the other owners' last reads.
	[[nodiscard]] bool _is_shared() const noexcept {
		return _data && cow_vector_header(_data).refs.load(std::memory_order_acquire) != 1;
	}

	// A sole owner skips the atomic decrement, since no one else can take a reference.
	void _release() noexcept {
		if (!_data) {
			return;
		}
		CowHeader& header = cow_vector_header(_data);
		if (!_is_shared() || header.refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
			header.destroy(_data, _size);
		}
	}

	void _adopt(T* data, size_t size) noexcept {
		_release();
		_data = data;
		_size = size;
	}

	// Fills new_data with count elements from first on, moving them only if no one else can see them.
	void _transfer(T* new_data, size_t first, size_t count) {
		if (_is_shared()) {
			std::uninitialized_copy_n(_data + first, count, new_data);
		}
		else {
			std::uninitialized_move_n(_data + first, count, new_data);
		}
	}

	// Moves to a new buffer holding the first count elements.
	void _reallocate(size_t new_cap, size_t count) {
		T* new_data = new_cap > 0 ? cow_vector_allocate<T>(new_cap) : nullptr;
		_transfer(new_data, 0, count);
		_adopt(new_data, count);
	}

	// Out of line, so the check in front of every mutable access stays cheap.
	[[gnu::noinline]] void _detach() { _reallocate(capacity(), _size); }

	void _ensure_unique() {
		if (_is_shared()) [[unlikely]] {
			_detach();
		}
	}

	[[nodiscard]] size_t _get_next_capacity(size_t min_cap) const {
		return std::max({ min_cap, capacity() * 2, size_t(1) });
	}

	// Building an element may copy this vector, into the element itself or elsewhere.
	// Copying or moving a T can't: any reference it holds made this vector shared beforehand.
	template <class... Args>
	[[nodiscard]] bool _built_a_sharer() const noexcept {
		constexpr bool from_element = sizeof...(Args) == 1 && (std::is_same_v<std::remove_cvref_t<Args>, T> && ...);
		if constexpr (from_element || std::is_trivially_constructible_v<T, Args...>) {
			return false;
		}
		else {
			return _is_shared();
		}
	}

	// Moves count elements built past the end to index in a new buffer, leaving the old one to its sharers.
	[[gnu::noinline]] void _move_built_to_new_buffer(size_t index, size_t count) {
		T* new_data = cow_vector_allocate<T>(capacity());
		std::uninitialized_move_n(_data + _size, count, new_data + index);
		std::destroy_n(_data + _size, count);
		_transfer(new_data, 0, index);
		_transfer(new_data + index + count, index, _size - index);
		_adopt(new_data, _size + count);
	}

	// Builds the element before the old buffer is released, so an argument may refer to an element.
	template <class... Args>
	[[gnu::noinline]] T& _emplace_back_slow(Args&&... args) {
		size_t new_cap = _size == capacity() ? _get_next_capacity(_size + 1) : capacity();
		T* new_data = cow_vector_allocate<T>(new_cap);
		new (new_data + _size) T(std::forward<Args>(args)...);
		_transfer(new_data, 0, _size);
		_adopt(new_data, _size + 1);
		return _data[_size - 1];
	}

	// Read before any detach, so the position may come from the shared buffer.
	template <class It>
	[[nodiscard]] size_t _index_of(It pos) const noexcept {
		fassert(pos.operator->() >= _data && pos.operator->() <= _data + _size, "iterator from another buffer");
		return pos.operator->() - _data;
	}

	// A shared buffer stays with its other owners, so its capacity is not worth matching.
	[[nodiscard]] size_t _reusable_capacity() const noexcept { return _is_shared() ? 0 : capacity(); }

	// Empties the vector, keeping its buffer when it can hold count elements.
	void _reset_for(size_t count) {
		clear();
		reserve(count);
	}

	// Has fill build count elements, then places them at index. They are built while the old elements
	// are still in place, so fill may read from this vector.
	template <class... Args, class Fill>
	T* _insert_with(size_t index, size_t count, Fill fill) {
		if (count == 0) {
			return _data + index;
		}
		if (count > max_size() - _size) [[unlikely]] {
			std::terminate();
		}
		size_t new_size = _size + count;
		if (new_size <= capacity() && !_is_shared()) {
			fill(_data + _size);
			if (_built_a_sharer<Args...>()) [[unlikely]] {
				_move_built_to_new_buffer(index, count);
				return _data + index;
			}
			std::rotate(_data + index, _data + _size, _data + new_size);
			_size = new_size;
		}
		else {
			size_t new_cap = new_size > capacity() ? _get_next_capacity(new_size) : capacity();
			T* new_data = cow_vector_allocate<T>(new_cap);
			fill(new_data + index);
			_transfer(new_data, 0, index);
			_transfer(new_data + index + count, index, _size - index);
			_adopt(new_data, new_size);
		}
		return _data + index;
	}

public:
	using value_type = T;
	using size_type = size_t;
	using difference_type = ptrdiff_t;
	using reference = const T&;
	using const_reference = const T&;
	using pointer = const T*;
	using const_pointer = const T*;

	// Elements are read-only through every accessor and iterator, so reading never clones a shared buffer.
	class const_iterator {
		const T* ptr_;

	public:
		using iterator_concept = std::contiguous_iterator_tag;
		using iterator_category = std::random_access_iterator_tag;
		using element_type = const T;
		using value_type = T;
		using difference_type = ptrdiff_t;
		using pointer = const T*;
		using reference = const T&;

		const_iterator(const T* ptr = nullptr) : ptr_(ptr) {}

		reference operator*() const { return *ptr_; }
		pointer operator->() const { return ptr_; }
		const_iterator& operator++() {
			++ptr_;
			return *this;
		}
		const_iterator operator++(int) {
			const_iterator tmp = *this;
			++ptr_;
			return tmp;
		}
		const_iterator& operator--() {
			--ptr_;
			return *this;
		}
		const_iterator operator--(int) {
			const_iterator tmp = *this;
			--ptr_;
			return tmp;
		}
		const_iterator& operator+=(difference_type n) {
			ptr_ += n;
			return *this;
		}
		const_iterator& operator-=(difference_type n) {
			ptr_ -= n;
			return *this;
		}
		const_iterator operator+(difference_type n) const { return const_iterator(ptr_ + n); }
		friend const_iterator operator+(difference_type n, const const_iterator& it) { return it + n; }
		const_iterator operator-(difference_type n) const { return const_iterator(ptr_ - n); }
		friend difference_type operator-(const const_iterator& a, const const_iterator& b) { return a.ptr_ - b.ptr_; }
		reference operator[](difference_type n) const { return ptr_[n]; }

		friend bool operator==(const const_iterator& a, const const_iterator& b) { return a.ptr_ == b.ptr_; }
		friend auto operator<=>(const const_iterator& a, const const_iterator& b) { return a.ptr_ <=> b.ptr_; }
	};

	using iterator = const_iterator;

	// An empty CowVector holds no buffer, so it costs no allocation until the first insertion.
	CowVector() noexcept = default;

	explicit CowVector(size_type count) {
		if (count == 0)
			return;
		_data = cow_vector_allocate<T>(count);
		std::uninitialized_value_construct_n(_data, count);
		_size = count;
	}

	CowVector(size_type count, const T& value) {
		if (count == 0)
			return;
		_data = cow_vector_allocate<T>(count);
		std::uninitialized_fill_n(_data, count, value);
		_size = count;
	}

	CowVector(std::initializer_list<T> init) : CowVector(init.begin(), init.end()) {}

	template <std::input_iterator InputIt>
	CowVector(InputIt first, InputIt last) {
		append_range(std::ranges::subrange(std::move(first), std::move(last)));
	}

	template <std::ranges::input_range R>
	CowVector(std::from_range_t, R&& range) {
		append_range(std::forward<R>(range));
	}

	// Copies share the buffer until one of them is written to.
	CowVector(const CowVector& other) noexcept : _data(other._data), _size(other._size) {
		if (_data) {
			cow_vector_header(_data).refs.fetch_add(1, std::memory_order_relaxed);
		}
	}

	CowVector(CowVector&& other) noexcept
			: _data(std::exchange(other._data, nullptr))
			, _size(std::exchange(other._size, 0)) {}

	~CowVector() { _release(); }

	// Assignment goes through a temporary, so `other` may live inside this vector's own elements.
	CowVector& operator=(const CowVector& other) noexcept {
		CowVector(other).swap(*this);
		return *this;
	}

	CowVector& operator=(CowVector&& other) noexcept {
		CowVector(std::move(other)).swap(*this);
		return *this;
	}

	CowVector& operator=(std::initializer_list<T> ilist) {
		assign(ilist);
		return *this;
	}

	// Element access
	const_reference at(size_type pos) const {
		fassert(pos < size(), "cow_vector::at out of range");
		return _data[pos];
	}

	const_reference operator[](size_type pos) const { return _data[pos]; }

	const_reference front() const { return _data[0]; }

	const_reference back() const { return _data[_size - 1]; }

	const T* data() const noexcept { return _data; }

	// Writing is explicit, and clones a shared buffer first.
	// The result stays valid until the size or capacity changes; take it again after copying the vector.
	[[nodiscard]] T* data_w() {
		_ensure_unique();
		return _data;
	}

	[[nodiscard]] std::span<T> span_w() { return std::span<T>(data_w(), _size); }

	// Taken by value, so it may be a copy of an element of this vector.
	void set(size_type pos, T value) {
		fassert(pos < size(), "cow_vector::set out of range");
		_ensure_unique();
		_data[pos] = std::move(value);
	}

	// Iterators
	const_iterator begin() const noexcept { return const_iterator(_data); }

	const_iterator cbegin() const noexcept { return const_iterator(_data); }

	const_iterator end() const noexcept { return const_iterator(_data + _size); }

	const_iterator cend() const noexcept { return const_iterator(_data + _size); }

	using const_reverse_iterator = std::reverse_iterator<const_iterator>;
	using reverse_iterator = const_reverse_iterator;

	const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }

	const_reverse_iterator crbegin() const noexcept { return rbegin(); }

	const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }

	const_reverse_iterator crend() const noexcept { return rend(); }

	// Capacity
	size_type max_size() const noexcept { return cow_vector_max_size<T>(); }

	bool empty() const noexcept { return _size == 0; }

	size_type size() const noexcept { return _size; }

	size_type capacity() const noexcept { return _data ? cow_vector_header(_data).capacity : 0; }

	// Grows geometrically, so reserving before each of many small appends stays linear overall.
	void reserve(size_type new_cap) {
		if (new_cap > capacity()) {
			_reallocate(_get_next_capacity(new_cap), _size);
		}
	}

	void shrink_to_fit() {
		if (capacity() > _size) {
			_reallocate(_size, _size);
		}
	}

	// Modifiers
	// A shared buffer is released rather than cloned, so clearing never copies or allocates.
	void clear() noexcept {
		if (_is_shared()) {
			_adopt(nullptr, 0);
		}
		else {
			std::destroy_n(_data, _size);
			_size = 0;
		}
	}

	void push_back(const T& value) { emplace_back(value); }

	void push_back(T&& value) { emplace_back(std::move(value)); }

	// The unshared, non-full case stays small so it inlines into the caller.
	template <class... Args>
	T& emplace_back(Args&&... args) {
		// Read into locals once, since the atomic load would make the compiler read the members again.
		T* data = _data;
		size_t size = _size;
		if (size < capacity() && !_is_shared()) [[likely]] {
			T* ptr = new (data + size) T(std::forward<Args>(args)...);
			if (_built_a_sharer<Args...>()) [[unlikely]] {
				_move_built_to_new_buffer(_size, 1);
				return _data[_size - 1];
			}
			_size = size + 1;
			return *ptr;
		}
		return _emplace_back_slow(std::forward<Args>(args)...);
	}

	void pop_back() {
		if (_size == 0) {
			return;
		}
		if (_is_shared()) [[unlikely]] {
			_reallocate(capacity(), _size - 1);
		}
		else {
			std::destroy_at(_data + --_size);
		}
	}

	void resize(size_type count) { resize(count, T()); }

	void resize(size_type count, const T& value) {
		if (count < _size) {
			if (_is_shared()) {
				_reallocate(count, count);
			}
			else {
				std::destroy_n(_data + count, _size - count);
				_size = count;
			}
		}
		else if (count > _size) {
			if (count <= capacity() && !_is_shared()) {
				std::uninitialized_fill_n(_data + _size, count - _size, value);
				_size = count;
				return;
			}
			// New elements are built before the old buffer is released, since `value` may live in it.
			size_t new_cap = count > capacity() ? _get_next_capacity(count) : capacity();
			T* new_data = cow_vector_allocate<T>(new_cap);
			std::uninitialized_fill_n(new_data + _size, count - _size, value);
			_transfer(new_data, 0, _size);
			_adopt(new_data, count);
		}
	}

	// Positions are read as offsets before any detach, so a const_iterator into a shared buffer works.
	template <class... Args>
	iterator emplace(const_iterator pos, Args&&... args) {
		size_t index = _index_of(pos);
		if (index < _size && _size < capacity() && !_is_shared()) {
			// Built first, since an argument may refer to an element that is about to move.
			T value(std::forward<Args>(args)...);
			if (!_built_a_sharer<Args...>()) [[likely]] {
				new (_data + _size) T(std::move(_data[_size - 1]));
				std::move_backward(_data + index, _data + _size - 1, _data + _size);
				++_size;
				_data[index] = std::move(value);
				return iterator(_data + index);
			}
			return iterator(_insert_with<T>(index, 1, [&](T* dest) { std::construct_at(dest, std::move(value)); }));
		}
		return iterator(_insert_with<Args...>(index, 1, [&](T* dest) {
			std::construct_at(dest, std::forward<Args>(args)...);
		}));
	}

	iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }

	iterator insert(const_iterator pos, T&& value) { return emplace(pos, std::move(value)); }

	iterator insert(const_iterator pos, size_type count, const T& value) {
		return iterator(_insert_with<T>(_index_of(pos), count, [&](T* dest) {
			std::uninitialized_fill_n(dest, count, value);
		}));
	}

	template <std::input_iterator InputIt>
	iterator insert(const_iterator pos, InputIt first, InputIt last) {
		return insert_range(pos, std::ranges::subrange(std::move(first), std::move(last)));
	}

	iterator insert(const_iterator pos, std::initializer_list<T> ilist) { return insert_range(pos, ilist); }

	template <std::ranges::input_range R>
	iterator insert_range(const_iterator pos, R&& range) {
		size_t index = _index_of(pos);
		if constexpr (std::ranges::forward_range<R> || std::ranges::sized_range<R>) {
			size_t count = std::ranges::distance(range);
			// void keeps the sharing check, since a lazy range may build its elements from this vector.
			return iterator(_insert_with<void>(index, count, [&](T* dest) {
				std::ranges::uninitialized_copy_n(std::ranges::begin(range), count, dest, dest + count);
			}));
		}
		else {
			// A single-pass range is buffered first, since its length is unknown.
			CowVector buffered;
			for (auto&& item : range) {
				buffered.emplace_back(std::forward<decltype(item)>(item));
			}
			if (!_data) {
				swap(buffered);
				return begin();
			}
			return insert_range(
					begin() + index,
					std::ranges::subrange(
							std::make_move_iterator(buffered.span_w().begin()),
							std::make_move_iterator(buffered.span_w().end())
					)
			);
		}
	}

	template <std::ranges::input_range R>
	void append_range(R&& range) {
		insert_range(end(), std::forward<R>(range));
	}

	iterator erase(const_iterator pos) { return erase(pos, pos + 1); }

	iterator erase(const_iterator first, const_iterator last) {
		size_t index = _index_of(first);
		size_t count = last - first;
		if (count == 0) {
			return iterator(_data + index);
		}
		if (_is_shared()) {
			size_t new_size = _size - count;
			T* new_data = new_size > 0 ? cow_vector_allocate<T>(new_size) : nullptr;
			_transfer(new_data, 0, index);
			_transfer(new_data + index, index + count, _size - index - count);
			_adopt(new_data, new_size);
		}
		else {
			std::move(_data + index + count, _data + _size, _data + index);
			std::destroy_n(_data + _size - count, count);
			_size -= count;
		}
		return iterator(_data + index);
	}

	// The new contents are built before the old ones are released, so they may come from this vector.
	template <std::ranges::input_range R>
	void assign_range(R&& range) {
		CowVector result;
		if constexpr (std::ranges::forward_range<R> || std::ranges::sized_range<R>) {
			result.reserve(std::max<size_t>(std::ranges::distance(range), _reusable_capacity()));
		}
		result.append_range(std::forward<R>(range));
		result.swap(*this);
	}

	void assign(size_type count, const T& value) {
		// Copied, since value may be an element that is about to be destroyed.
		const T copy(value);
		_reset_for(count);
		insert(end(), count, copy);
	}

	template <std::input_iterator InputIt>
	void assign(InputIt first, InputIt last) {
		assign_range(std::ranges::subrange(std::move(first), std::move(last)));
	}

	void assign(std::initializer_list<T> ilist) {
		_reset_for(ilist.size());
		append_range(ilist);
	}

	void swap(CowVector& other) noexcept {
		std::swap(_data, other._data);
		std::swap(_size, other._size);
	}

	// COW-specific method to check if buffer is shared
	bool is_shared() const noexcept { return _is_shared(); }

	size_t use_count() const noexcept {
		return _data ? cow_vector_header(_data).refs.load(std::memory_order_relaxed) : 0;
	}

	operator std::span<const T>() const noexcept { return std::span<const T>(_data, _size); }
};

// Non-member functions
// Raw pointers let the standard algorithms compare trivial types with memcmp.
template <class T>
bool operator==(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	return std::equal(lhs.data(), lhs.data() + lhs.size(), rhs.data(), rhs.data() + rhs.size());
}

// Types that only define operator< are ordered through it.
template <class T>
	requires requires(const T& value) { value < value; }
auto operator<=>(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	auto compare = [](const T& a, const T& b) {
		if constexpr (std::three_way_comparable<T>) {
			return a <=> b;
		}
		else {
			return a < b	? std::weak_ordering::less
					: b < a ? std::weak_ordering::greater
							: std::weak_ordering::equivalent;
		}
	};
	return std::lexicographical_compare_three_way(
			lhs.data(), lhs.data() + lhs.size(), rhs.data(), rhs.data() + rhs.size(), compare
	);
}

// Nothing is detached when no element matches. The predicate is never copied, so it may keep state.
template <class T, class Predicate>
size_t erase_if(CowVector<T>& vector, Predicate predicate) {
	auto found = std::find_if(vector.begin(), vector.end(), std::ref(predicate));
	if (found == vector.end()) {
		return 0;
	}
	size_t index = found - vector.begin();
	std::span<T> data = vector.span_w();
	size_t kept = index;
	for (size_t i = index + 1; i < data.size(); ++i) {
		if (!predicate(std::as_const(data[i]))) {
			data[kept++] = std::move(data[i]);
		}
	}
	size_t removed = data.size() - kept;
	vector.erase(vector.begin() + kept, vector.end());
	return removed;
}

template <class T, class U>
size_t erase(CowVector<T>& vector, const U& value) {
	if constexpr (std::is_same_v<T, U>) {
		// Copied, since value may be an element that is overwritten while erasing.
		const T copy(value);
		return erase_if(vector, [&](const T& element) { return element == copy; });
	}
	return erase_if(vector, [&](const T& element) { return element == value; });
}

template <class T>
void swap(CowVector<T>& lhs, CowVector<T>& rhs) noexcept {
	lhs.swap(rhs);
}

} //namespace feather
