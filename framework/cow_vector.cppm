export module feather.framework:cow_vector;

import std.compat;
import :assert;

namespace feather {

// Buffers go through the global operator new so every binary frees them on the heap that allocated them.
template <class T>
T* cow_vector_allocate(size_t count) {
	return static_cast<T*>(::operator new(sizeof(T) * count, std::align_val_t(alignof(T))));
}

template <class T>
void cow_vector_free(T* data) noexcept {
	::operator delete(data, std::align_val_t(alignof(T)));
}

} // namespace feather

export namespace feather {

template <class T>
class CowVector {
private:
	struct buffer {
		T* data;
		size_t size;
		size_t capacity;

		buffer(size_t cap = 0) : data(cap > 0 ? cow_vector_allocate<T>(cap) : nullptr), size(0), capacity(cap) {}

		~buffer() {
			if (data) {
				// Destroy all constructed elements
				for (size_t i = 0; i < size; ++i) {
					data[i].~T();
				}
				cow_vector_free(data);
			}
		}

		// Non-copyable, non-movable
		buffer(const buffer&) = delete;
		buffer& operator=(const buffer&) = delete;
		buffer(buffer&&) = delete;
		buffer& operator=(buffer&&) = delete;
	};

	std::shared_ptr<buffer> _buf;

	// Ensure we have a unique copy of the buffer
	void _ensure_unique() {
		if (!_buf || _buf.use_count() > 1) {
			auto new_buf = std::make_shared<buffer>(_buf ? std::max(_buf->capacity, _buf->size) : 0);
			if (_buf && _buf->size > 0) {
				new_buf->size = _buf->size;
				// Copy construct elements
				for (size_t i = 0; i < _buf->size; ++i) {
					new (new_buf->data + i) T(_buf->data[i]);
				}
			}
			_buf = new_buf;
		}
	}

	[[nodiscard]] size_t _get_next_capacity(size_t min_cap) const {
		return std::max({ min_cap, _buf->capacity * 2, size_t(1) });
	}

	// Moves the elements into new_data, then frees the old storage.
	void _relocate(T* new_data, size_t new_cap) {
		for (size_t i = 0; i < _buf->size; ++i) {
			new (new_data + i) T(std::move(_buf->data[i]));
			_buf->data[i].~T();
		}
		cow_vector_free(_buf->data);
		_buf->data = new_data;
		_buf->capacity = new_cap;
	}

	void _ensure_capacity(size_t min_cap) {
		_ensure_unique();
		if (_buf->capacity < min_cap) {
			size_t new_cap = _get_next_capacity(min_cap);
			_relocate(cow_vector_allocate<T>(new_cap), new_cap);
		}
	}

	// Builds the element in the new storage before the old one is freed, so an argument may refer to an element.
	template <typename... Args>
	T& _emplace_back_slow(Args&&... args) {
		_ensure_unique();
		size_t n = _buf->size;
		if (n == _buf->capacity) {
			size_t new_cap = _get_next_capacity(n + 1);
			T* new_data = cow_vector_allocate<T>(new_cap);
			new (new_data + n) T(std::forward<Args>(args)...);
			_relocate(new_data, new_cap);
		}
		else {
			new (_buf->data + n) T(std::forward<Args>(args)...);
		}
		_buf->size = n + 1;
		return _buf->data[n];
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
		using iterator_category = std::contiguous_iterator_tag;
		using iterator_concept = std::contiguous_iterator_tag;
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
		bool operator!=(const iterator& other) const { return ptr_ != other.ptr_; }
		bool operator<(const iterator& other) const { return ptr_ < other.ptr_; }
		bool operator<=(const iterator& other) const { return ptr_ <= other.ptr_; }
		bool operator>(const iterator& other) const { return ptr_ > other.ptr_; }
		bool operator>=(const iterator& other) const { return ptr_ >= other.ptr_; }
	};

	class const_iterator {
		const T* ptr_;

	public:
		using iterator_category = std::contiguous_iterator_tag;
		using iterator_concept = std::contiguous_iterator_tag;
		using value_type = T;
		using difference_type = ptrdiff_t;
		using pointer = const T*;
		using reference = const T&;

		const_iterator(const T* ptr = nullptr) : ptr_(ptr) {}
		const_iterator(const iterator& it) : ptr_(&(*it)) {}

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
		difference_type operator-(const const_iterator& other) const { return ptr_ - other.ptr_; }
		reference operator[](difference_type n) const { return ptr_[n]; }

		bool operator==(const const_iterator& other) const { return ptr_ == other.ptr_; }
		bool operator!=(const const_iterator& other) const { return ptr_ != other.ptr_; }
		bool operator<(const const_iterator& other) const { return ptr_ < other.ptr_; }
		bool operator<=(const const_iterator& other) const { return ptr_ <= other.ptr_; }
		bool operator>(const const_iterator& other) const { return ptr_ > other.ptr_; }
		bool operator>=(const const_iterator& other) const { return ptr_ >= other.ptr_; }
	};

	// An empty CowVector holds no buffer, so it costs no allocation until the first insertion.
	CowVector() noexcept = default;

	explicit CowVector(size_type count) {
		if (count == 0)
			return;
		_buf = std::make_shared<buffer>(count);
		_buf->size = count;
		for (size_t i = 0; i < count; ++i) {
			new (_buf->data + i) T();
		}
	}

	CowVector(size_type count, const T& value) {
		if (count == 0)
			return;
		_buf = std::make_shared<buffer>(count);
		_buf->size = count;
		for (size_t i = 0; i < count; ++i) {
			new (_buf->data + i) T(value);
		}
	}

	CowVector(std::initializer_list<T> init) {
		if (init.size() == 0)
			return;
		_buf = std::make_shared<buffer>(init.size());
		_buf->size = init.size();
		size_t i = 0;
		for (const auto& item : init) {
			new (_buf->data + i++) T(item);
		}
	}

	template <std::forward_iterator InputIt>
	CowVector(InputIt first, InputIt last) {
		size_t count = std::distance(first, last);
		if (count == 0)
			return;
		_buf = std::make_shared<buffer>(count);
		_buf->size = count;
		size_t i = 0;
		for (auto it = first; it != last; ++it) {
			new (_buf->data + i++) T(*it);
		}
	}

	// Copy constructor - COW magic happens here!
	CowVector(const CowVector& other) : _buf(other._buf) {}

	// Move constructor
	CowVector(CowVector&& other) noexcept : _buf(std::move(other._buf)) {}

	// Assignment operators
	CowVector& operator=(const CowVector& other) {
		if (this != &other) {
			_buf = other._buf;
		}
		return *this;
	}

	CowVector& operator=(CowVector&& other) noexcept {
		if (this != &other) {
			_buf = std::move(other._buf);
		}
		return *this;
	}

	CowVector& operator=(std::initializer_list<T> ilist) {
		clear();
		reserve(ilist.size());
		for (const auto& item : ilist) {
			push_back(item);
		}
		return *this;
	}

	// Element access
	reference at(size_type pos) {
		fassert(pos < size(), "cow_vector::at out of range");
		_ensure_unique();
		return _buf->data[pos];
	}

	const_reference at(size_type pos) const {
		fassert(pos < size(), "cow_vector::at out of range");
		return _buf->data[pos];
	}

	reference operator[](size_type pos) {
		_ensure_unique();
		return _buf->data[pos];
	}

	const_reference operator[](size_type pos) const { return _buf->data[pos]; }

	reference front() {
		_ensure_unique();
		return _buf->data[0];
	}

	const_reference front() const { return _buf->data[0]; }

	reference back() {
		_ensure_unique();
		return _buf->data[_buf->size - 1];
	}

	const_reference back() const { return _buf->data[_buf->size - 1]; }

	T* data() {
		_ensure_unique();
		return _buf->data;
	}

	const T* data() const noexcept { return _buf ? _buf->data : nullptr; }

	// Iterators
	iterator begin() {
		_ensure_unique();
		return iterator(_buf->data);
	}

	const_iterator begin() const noexcept { return const_iterator(_buf ? _buf->data : nullptr); }

	const_iterator cbegin() const noexcept { return const_iterator(_buf ? _buf->data : nullptr); }

	iterator end() {
		_ensure_unique();
		return iterator(_buf->data + _buf->size);
	}

	const_iterator end() const noexcept { return const_iterator(_buf ? _buf->data + _buf->size : nullptr); }

	const_iterator cend() const noexcept { return const_iterator(_buf ? _buf->data + _buf->size : nullptr); }

	// Capacity
	bool empty() const noexcept { return !_buf || _buf->size == 0; }

	size_type size() const noexcept { return _buf ? _buf->size : 0; }

	size_type capacity() const noexcept { return _buf ? _buf->capacity : 0; }

	void reserve(size_type new_cap) {
		if (new_cap > capacity()) {
			_ensure_capacity(new_cap);
		}
	}

	void shrink_to_fit() {
		if (_buf && _buf->capacity > _buf->size) {
			_ensure_unique();
			if (_buf->size == 0) {
				if (_buf->data) {
					cow_vector_free(_buf->data);
					_buf->data = nullptr;
				}
				_buf->capacity = 0;
			}
			else {
				T* new_data = cow_vector_allocate<T>(_buf->size);
				for (size_t i = 0; i < _buf->size; ++i) {
					new (new_data + i) T(std::move(_buf->data[i]));
					_buf->data[i].~T();
				}
				cow_vector_free(_buf->data);
				_buf->data = new_data;
				_buf->capacity = _buf->size;
			}
		}
	}

	// Modifiers
	// A shared buffer is released rather than cloned, so clearing never copies or allocates.
	void clear() noexcept {
		if (_buf && _buf.use_count() > 1) {
			_buf.reset();
		}
		else if (_buf && _buf->size > 0) {
			for (size_t i = 0; i < _buf->size; ++i) {
				_buf->data[i].~T();
			}
			_buf->size = 0;
		}
	}

	void push_back(const T& value) { emplace_back(value); }

	void push_back(T&& value) { emplace_back(std::move(value)); }

	// The unshared, non-full case stays small so it inlines into the caller.
	template <typename... Args>
	reference emplace_back(Args&&... args) {
		if (_buf && _buf.use_count() == 1 && _buf->size < _buf->capacity) {
			T* ptr = new (_buf->data + _buf->size) T(std::forward<Args>(args)...);
			++_buf->size;
			return *ptr;
		}
		return _emplace_back_slow(std::forward<Args>(args)...);
	}

	void pop_back() {
		if (_buf && _buf->size > 0) {
			_ensure_unique();
			--_buf->size;
			_buf->data[_buf->size].~T();
		}
	}

	void resize(size_type count) { resize(count, T()); }

	void resize(size_type count, const T& value) {
		if (count == size()) {
			return;
		}
		if (count > size()) {
			// New elements are built before the old storage is freed, since `value` may live in it.
			_ensure_unique();
			T* target = _buf->data;
			size_t new_cap = _buf->capacity;
			if (count > new_cap) {
				new_cap = _get_next_capacity(count);
				target = cow_vector_allocate<T>(new_cap);
			}
			for (size_t i = _buf->size; i < count; ++i) {
				new (target + i) T(value);
			}
			if (target != _buf->data) {
				_relocate(target, new_cap);
			}
		}
		else if (count < size()) {
			_ensure_unique();
			for (size_t i = count; i < _buf->size; ++i) {
				_buf->data[i].~T();
			}
		}
		_buf->size = count;
	}

	void swap(CowVector& other) noexcept { _buf.swap(other._buf); }

	// COW-specific method to check if buffer is shared
	bool is_shared() const noexcept { return _buf && _buf.use_count() > 1; }

	size_t use_count() const noexcept { return _buf ? _buf.use_count() : 0; }

	operator std::span<const T>() const noexcept { return std::span<const T>(data(), size()); }
};

// Non-member functions
template <typename T>
bool operator==(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	if (lhs.size() != rhs.size())
		return false;
	return std::equal(lhs.begin(), lhs.end(), rhs.begin());
}

template <typename T>
bool operator!=(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	return !(lhs == rhs);
}

template <typename T>
bool operator<(const CowVector<T>& lhs, const CowVector<T>& rhs) {
	return std::lexicographical_compare(lhs.begin(), lhs.end(), rhs.begin(), rhs.end());
}

template <typename T>
void swap(CowVector<T>& lhs, CowVector<T>& rhs) noexcept {
	lhs.swap(rhs);
}

} //namespace feather
