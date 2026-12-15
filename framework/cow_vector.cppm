module;

#if defined(_MSC_VER) || defined(__MINGW32__)
#include <malloc.h>
#define aligned_alloc(align, size) _aligned_malloc(size, align)
#define aligned_free _aligned_free
#elifdef __linux__
#include <malloc.h>
#include <stdlib.h>
#define aligned_free free
#else
#define aligned_free free
#endif

export module feather.framework:cow_vector;

import std.compat;

export namespace feather {

template <class T>
class CowVector {
private:
	struct buffer {
		T* data;
		size_t size;
		size_t capacity;

		buffer(size_t cap = 0)
				: data(cap > 0 ? static_cast<T*>(aligned_alloc(alignof(T), sizeof(T) * cap)) : nullptr)
				, size(0)
				, capacity(cap) {}

		~buffer() {
			if (data) {
				// Destroy all constructed elements
				for (size_t i = 0; i < size; ++i) {
					data[i].~T();
				}
				aligned_free(data);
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
	void ensure_unique() {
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

	void ensure_capacity(size_t min_cap) {
		ensure_unique();
		if (_buf->capacity < min_cap) {
			size_t new_cap = std::max(min_cap, _buf->capacity * 2);
			if (new_cap == 0)
				new_cap = 1;

			T* new_data = static_cast<T*>(aligned_alloc(alignof(T), sizeof(T) * new_cap));

			// Move construct elements to new buffer
			for (size_t i = 0; i < _buf->size; ++i) {
				new (new_data + i) T(std::move(_buf->data[i]));
				_buf->data[i].~T();
			}

			aligned_free(_buf->data);
			_buf->data = new_data;
			_buf->capacity = new_cap;
		}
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
		using iterator_category = std::random_access_iterator_tag;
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
		using iterator_category = std::random_access_iterator_tag;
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

	template <std::input_iterator InputIt>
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
		if (pos >= size()) {
			throw std::out_of_range("cow_vector::at");
		}
		ensure_unique();
		return _buf->data[pos];
	}

	const_reference at(size_type pos) const {
		if (pos >= size()) {
			throw std::out_of_range("cow_vector::at");
		}
		return _buf->data[pos];
	}

	reference operator[](size_type pos) {
		ensure_unique();
		return _buf->data[pos];
	}

	const_reference operator[](size_type pos) const { return _buf->data[pos]; }

	reference front() {
		ensure_unique();
		return _buf->data[0];
	}

	const_reference front() const { return _buf->data[0]; }

	reference back() {
		ensure_unique();
		return _buf->data[_buf->size - 1];
	}

	const_reference back() const { return _buf->data[_buf->size - 1]; }

	T* data() {
		ensure_unique();
		return _buf->data;
	}

	const T* data() const noexcept { return _buf ? _buf->data : nullptr; }

	// Iterators
	iterator begin() {
		ensure_unique();
		return iterator(_buf->data);
	}

	const_iterator begin() const noexcept { return const_iterator(_buf ? _buf->data : nullptr); }

	const_iterator cbegin() const noexcept { return const_iterator(_buf ? _buf->data : nullptr); }

	iterator end() {
		ensure_unique();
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
			ensure_capacity(new_cap);
		}
	}

	void shrink_to_fit() {
		if (_buf && _buf->capacity > _buf->size) {
			ensure_unique();
			if (_buf->size == 0) {
				if (_buf->data) {
					aligned_free(_buf->data);
					_buf->data = nullptr;
				}
				_buf->capacity = 0;
			}
			else {
				T* new_data = static_cast<T*>(aligned_alloc(alignof(T), sizeof(T) * _buf->size));
				for (size_t i = 0; i < _buf->size; ++i) {
					new (new_data + i) T(std::move(_buf->data[i]));
					_buf->data[i].~T();
				}
				aligned_free(_buf->data);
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

	// Growing frees the old storage, so an argument that refers to an element is copied out before that.
	template <typename... Args>
	reference emplace_back(Args&&... args) {
		if (size() == capacity()) {
			T grown(std::forward<Args>(args)...);
			ensure_capacity(size() + 1);
			T* ptr = _buf->data + _buf->size;
			new (ptr) T(std::move(grown));
			++_buf->size;
			return *ptr;
		}
		ensure_capacity(size() + 1);
		T* ptr = _buf->data + _buf->size;
		new (ptr) T(std::forward<Args>(args)...);
		++_buf->size;
		return *ptr;
	}

	void pop_back() {
		if (_buf && _buf->size > 0) {
			ensure_unique();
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
			// As in emplace_back, growing must not free the storage `value` may live in.
			std::optional<T> copy;
			if (count > capacity()) {
				copy.emplace(value);
			}
			const T& source = copy ? *copy : value;
			ensure_capacity(count);
			for (size_t i = _buf->size; i < count; ++i) {
				new (_buf->data + i) T(source);
			}
		}
		else if (count < size()) {
			ensure_unique();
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
