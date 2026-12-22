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

	void _release() noexcept {
		if (_data && cow_vector_header(_data).refs.fetch_sub(1, std::memory_order_acq_rel) == 1) {
			cow_vector_header(_data).destroy(_data, _size);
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

	// Builds the element before the old buffer is released, so an argument may refer to an element.
	template <typename... Args>
	[[gnu::noinline]] T& _emplace_back_slow(Args&&... args) {
		size_t new_cap = _size == capacity() ? _get_next_capacity(_size + 1) : capacity();
		T* new_data = cow_vector_allocate<T>(new_cap);
		new (new_data + _size) T(std::forward<Args>(args)...);
		_transfer(new_data, 0, _size);
		_adopt(new_data, _size + 1);
		return _data[_size - 1];
	}

	// Read before any detach, so the position may come from the shared buffer.
	template <typename It>
	[[nodiscard]] size_t _index_of(It pos) const noexcept {
		fassert(pos.operator->() >= _data && pos.operator->() <= _data + _size, "iterator from another buffer");
		return pos.operator->() - _data;
	}

	// Has fill build count elements, then places them at index. They are built while the old elements
	// are still in place, so fill may read from this vector.
	template <typename Fill>
	T* _insert_with(size_t index, size_t count, Fill fill) {
		if (count == 0) {
			_ensure_unique();
			return _data + index;
		}
		size_t new_size = _size + count;
		if (new_size <= capacity() && !_is_shared()) {
			fill(_data + _size);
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
	using reference = T&;
	using const_reference = const T&;
	using pointer = T*;
	using const_pointer = const T*;

	// Iterator classes
	class iterator {
		T* ptr_;

	public:
		using iterator_concept = std::contiguous_iterator_tag;
		using iterator_category = std::random_access_iterator_tag;
		using element_type = T;
		using value_type = T;
		using difference_type = ptrdiff_t;
		using pointer = T*;
		using reference = T&;

		iterator(T* ptr = nullptr) : ptr_(ptr) {}

		reference operator*() const { return *ptr_; }
		pointer operator->() const { return ptr_; }
		iterator& operator++() {
			++ptr_;
			return *this;
		}
		iterator operator++(int) {
			iterator tmp = *this;
			++ptr_;
			return tmp;
		}
		iterator& operator--() {
			--ptr_;
			return *this;
		}
		iterator operator--(int) {
			iterator tmp = *this;
			--ptr_;
			return tmp;
		}
		iterator& operator+=(difference_type n) {
			ptr_ += n;
			return *this;
		}
		iterator& operator-=(difference_type n) {
			ptr_ -= n;
			return *this;
		}
		iterator operator+(difference_type n) const { return iterator(ptr_ + n); }
		friend iterator operator+(difference_type n, const iterator& it) { return it + n; }
		iterator operator-(difference_type n) const { return iterator(ptr_ - n); }
		difference_type operator-(const iterator& other) const { return ptr_ - other.ptr_; }
		reference operator[](difference_type n) const { return ptr_[n]; }

		bool operator==(const iterator& other) const { return ptr_ == other.ptr_; }
		auto operator<=>(const iterator& other) const { return ptr_ <=> other.ptr_; }
	};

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
		const_iterator(const iterator& it) : ptr_(it.operator->()) {}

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
		// Friends, so an iterator converts on either side.
		friend difference_type operator-(const const_iterator& a, const const_iterator& b) { return a.ptr_ - b.ptr_; }
		reference operator[](difference_type n) const { return ptr_[n]; }

		friend bool operator==(const const_iterator& a, const const_iterator& b) { return a.ptr_ == b.ptr_; }
		friend auto operator<=>(const const_iterator& a, const const_iterator& b) { return a.ptr_ <=> b.ptr_; }
	};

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
	// Mutable access checks ownership on every call; in hot loops take data() or iterate instead.
	reference at(size_type pos) {
		fassert(pos < size(), "cow_vector::at out of range");
		_ensure_unique();
		return _data[pos];
	}

	const_reference at(size_type pos) const {
		fassert(pos < size(), "cow_vector::at out of range");
		return _data[pos];
	}

	reference operator[](size_type pos) {
		_ensure_unique();
		return _data[pos];
	}

	const_reference operator[](size_type pos) const { return _data[pos]; }

	reference front() {
		_ensure_unique();
		return _data[0];
	}

	const_reference front() const { return _data[0]; }

	reference back() {
		_ensure_unique();
		return _data[_size - 1];
	}

	const_reference back() const { return _data[_size - 1]; }

	T* data() {
		_ensure_unique();
		return _data;
	}

	const T* data() const noexcept { return _data; }

	// Iterators
	iterator begin() {
		_ensure_unique();
		return iterator(_data);
	}

	const_iterator begin() const noexcept { return const_iterator(_data); }

	// On a mutable vector these detach, so they stay valid beside end() or operator[] in one expression.
	const_iterator cbegin() { return begin(); }

	const_iterator cbegin() const noexcept { return const_iterator(_data); }

	iterator end() {
		_ensure_unique();
		return iterator(_data + _size);
	}

	const_iterator end() const noexcept { return const_iterator(_data + _size); }

	const_iterator cend() { return end(); }

	const_iterator cend() const noexcept { return const_iterator(_data + _size); }

	using reverse_iterator = std::reverse_iterator<iterator>;
	using const_reverse_iterator = std::reverse_iterator<const_iterator>;

	reverse_iterator rbegin() { return reverse_iterator(end()); }

	const_reverse_iterator rbegin() const noexcept { return const_reverse_iterator(end()); }

	const_reverse_iterator crbegin() const noexcept { return rbegin(); }

	reverse_iterator rend() { return reverse_iterator(begin()); }

	const_reverse_iterator rend() const noexcept { return const_reverse_iterator(begin()); }

	const_reverse_iterator crend() const noexcept { return rend(); }

	// Capacity
	size_type max_size() const noexcept { return std::numeric_limits<difference_type>::max() / sizeof(T); }

	bool empty() const noexcept { return _size == 0; }

	size_type size() const noexcept { return _size; }

	size_type capacity() const noexcept { return _data ? cow_vector_header(_data).capacity : 0; }

	void reserve(size_type new_cap) {
		if (new_cap > capacity()) {
			_reallocate(new_cap, _size);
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
	template <typename... Args>
	reference emplace_back(Args&&... args) {
		if (_size < capacity() && !_is_shared()) [[likely]] {
			T* ptr = new (_data + _size) T(std::forward<Args>(args)...);
			++_size;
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
				_reallocate(capacity(), count);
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
	template <typename... Args>
	iterator emplace(const_iterator pos, Args&&... args) {
		return iterator(_insert_with(_index_of(pos), 1, [&](T* dest) {
			std::construct_at(dest, std::forward<Args>(args)...);
		}));
	}

	iterator insert(const_iterator pos, const T& value) { return emplace(pos, value); }

	iterator insert(const_iterator pos, T&& value) { return emplace(pos, std::move(value)); }

	iterator insert(const_iterator pos, size_type count, const T& value) {
		return iterator(_insert_with(_index_of(pos), count, [&](T* dest) {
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
			return iterator(_insert_with(index, count, [&](T* dest) {
				std::ranges::uninitialized_copy_n(std::ranges::begin(range), count, dest, dest + count);
			}));
		}
		else {
			// A single-pass range is buffered first, since its length is unknown.
			CowVector buffered;
			for (auto&& item : range) {
				buffered.emplace_back(std::forward<decltype(item)>(item));
			}
			return insert_range(
					std::as_const(*this).begin() + index,
					std::ranges::subrange(
							std::make_move_iterator(buffered.begin()), std::make_move_iterator(buffered.end())
					)
			);
		}
	}

	template <std::ranges::input_range R>
	void append_range(R&& range) {
		insert_range(std::as_const(*this).end(), std::forward<R>(range));
	}

	iterator erase(const_iterator pos) { return erase(pos, pos + 1); }

	iterator erase(const_iterator first, const_iterator last) {
		size_t index = _index_of(first);
		size_t count = last - first;
		if (count == 0) {
			_ensure_unique();
		}
		else if (_is_shared()) {
			T* new_data = cow_vector_allocate<T>(capacity());
			_transfer(new_data, 0, index);
			_transfer(new_data + index, index + count, _size - index - count);
			_adopt(new_data, _size - count);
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
		result.reserve(capacity());
		result.append_range(std::forward<R>(range));
		result.swap(*this);
	}

	void assign(size_type count, const T& value) {
		CowVector result;
		result.reserve(std::max(count, capacity()));
		result.insert(std::as_const(result).end(), count, value);
		result.swap(*this);
	}

	template <std::input_iterator InputIt>
	void assign(InputIt first, InputIt last) {
		assign_range(std::ranges::subrange(std::move(first), std::move(last)));
	}

	void assign(std::initializer_list<T> ilist) { assign_range(ilist); }

	void swap(CowVector& other) noexcept {
		std::swap(_data, other._data);
		std::swap(_size, other._size);
	}

	// COW-specific method to check if buffer is shared
	bool is_shared() const noexcept { return _is_shared(); }

	size_t use_count() const noexcept {
		return _data ? cow_vector_header(_data).refs.load(std::memory_order_relaxed) : 0;
	}

	// The mutable overload outranks span's range constructor, which would call the detaching data().
	operator std::span<const T>() noexcept { return std::span<const T>(_data, _size); }

	operator std::span<const T>() const noexcept { return std::span<const T>(_data, _size); }
};

// Non-member functions
// Raw pointers let the standard algorithms compare trivial types with memcmp.
template <typename T>
bool operator==(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	return std::equal(lhs.data(), lhs.data() + lhs.size(), rhs.data(), rhs.data() + rhs.size());
}

// Types that only define operator< are ordered through it.
template <typename T>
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

// Nothing is detached when no element matches.
template <typename T, typename Predicate>
size_t erase_if(CowVector<T>& vector, Predicate predicate) {
	const auto& view = std::as_const(vector);
	auto found = std::find_if(view.begin(), view.end(), predicate);
	if (found == view.end()) {
		return 0;
	}
	size_t index = found - view.begin();
	T* data = vector.data();
	size_t kept = index;
	for (size_t i = index + 1; i < vector.size(); ++i) {
		if (!predicate(data[i])) {
			data[kept++] = std::move(data[i]);
		}
	}
	size_t removed = vector.size() - kept;
	vector.erase(view.begin() + kept, view.end());
	return removed;
}

template <typename T, typename U>
size_t erase(CowVector<T>& vector, const U& value) {
	return erase_if(vector, [&](const T& element) { return element == value; });
}

template <typename T>
void swap(CowVector<T>& lhs, CowVector<T>& rhs) noexcept {
	lhs.swap(rhs);
}

} //namespace feather
