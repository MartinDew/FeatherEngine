module feather.reflection;

import std.compat;

namespace feather {

// Constructors
VariantArray::VariantArray() noexcept = default;

VariantArray::VariantArray(size_type count) : _data(count) {}

VariantArray::VariantArray(size_type count, const Variant& value) : _data(count, value) {}

VariantArray::VariantArray(std::initializer_list<Variant> ilist) : _data(ilist) {}

// Explicit instantiations for common iterator types
template VariantArray::VariantArray(Variant*, Variant*);
template VariantArray::VariantArray(const Variant*, const Variant*);

// Copy and move
VariantArray::VariantArray(const VariantArray& other) = default;
VariantArray::VariantArray(VariantArray&& other) noexcept = default;
VariantArray& VariantArray::operator=(const VariantArray& other) = default;
VariantArray& VariantArray::operator=(VariantArray&& other) noexcept = default;

VariantArray& VariantArray::operator=(std::initializer_list<Variant> ilist) {
	_data = CowVector<Variant>(ilist);
	return *this;
}

VariantArray::~VariantArray() = default;

// Element access
Variant& VariantArray::at(size_type pos) {
	fassert(pos < size(), "VariantArray::at out of range");
	return _data.write()[pos];
}

const Variant& VariantArray::at(size_type pos) const {
	return _data.at(pos);
}

Variant& VariantArray::operator[](size_type pos) {
	return _data.write()[pos];
}

const Variant& VariantArray::operator[](size_type pos) const {
	return _data[pos];
}

Variant& VariantArray::front() {
	return _data.write().front();
}

const Variant& VariantArray::front() const {
	return _data.front();
}

Variant& VariantArray::back() {
	return _data.write().back();
}

const Variant& VariantArray::back() const {
	return _data.back();
}

// Iterators
VariantArray::iterator VariantArray::begin() {
	return iterator(_data.write().data());
}

VariantArray::const_iterator VariantArray::begin() const noexcept {
	return const_iterator(_data.data());
}

VariantArray::const_iterator VariantArray::cbegin() const noexcept {
	return const_iterator(_data.data());
}

VariantArray::iterator VariantArray::end() {
	return iterator(_data.write().data() + _data.size());
}

VariantArray::const_iterator VariantArray::end() const noexcept {
	return const_iterator(_data.data() + _data.size());
}

VariantArray::const_iterator VariantArray::cend() const noexcept {
	return const_iterator(_data.data() + _data.size());
}

// Capacity
bool VariantArray::empty() const noexcept {
	return _data.empty();
}

VariantArray::size_type VariantArray::size() const noexcept {
	return _data.size();
}

VariantArray::size_type VariantArray::capacity() const noexcept {
	return _data.capacity();
}

void VariantArray::reserve(size_type new_cap) {
	_data.reserve(new_cap);
}

void VariantArray::shrink_to_fit() {
	_data.shrink_to_fit();
}

// Modifiers
void VariantArray::clear() noexcept {
	_data.clear();
}

void VariantArray::push_back(const Variant& value) {
	_data.push_back(value);
}

void VariantArray::push_back(Variant&& value) {
	_data.push_back(std::move(value));
}

template <typename... Args>
Variant& VariantArray::emplace_back(Args&&... args) {
	return _data.emplace_back(std::forward<Args>(args)...);
}

// Explicit instantiation for common cases
template FEATHER_REFLECTION_API Variant& VariantArray::emplace_back();
template FEATHER_REFLECTION_API Variant& VariantArray::emplace_back(Variant&&);
template FEATHER_REFLECTION_API Variant& VariantArray::emplace_back(const Variant&);

void VariantArray::pop_back() {
	_data.pop_back();
}

void VariantArray::resize(size_type count) {
	_data.resize(count);
}

void VariantArray::resize(size_type count, const Variant& value) {
	_data.resize(count, value);
}

// COW-specific
bool VariantArray::is_shared() const noexcept {
	return _data.is_shared();
}

size_t VariantArray::use_count() const noexcept {
	return _data.use_count();
}

// Comparison
bool VariantArray::operator==(const VariantArray& other) const {
	if (_data.data() == other._data.data() && _data.size() == other._data.size())
		return true;
	return _data == other._data;
}

bool VariantArray::operator!=(const VariantArray& other) const {
	return !(*this == other);
}

// Iterator implementations
VariantArray::iterator::iterator(Variant* ptr) : ptr_(ptr) {}

Variant& VariantArray::iterator::operator*() const {
	return *ptr_;
}
Variant* VariantArray::iterator::operator->() const {
	return ptr_;
}

VariantArray::iterator& VariantArray::iterator::operator++() {
	++ptr_;
	return *this;
}

VariantArray::iterator VariantArray::iterator::operator++(int) {
	iterator tmp = *this;
	++ptr_;
	return tmp;
}

VariantArray::iterator& VariantArray::iterator::operator--() {
	--ptr_;
	return *this;
}

VariantArray::iterator VariantArray::iterator::operator--(int) {
	iterator tmp = *this;
	--ptr_;
	return tmp;
}

VariantArray::iterator& VariantArray::iterator::operator+=(difference_type n) {
	ptr_ += n;
	return *this;
}

VariantArray::iterator& VariantArray::iterator::operator-=(difference_type n) {
	ptr_ -= n;
	return *this;
}

VariantArray::iterator VariantArray::iterator::operator+(difference_type n) const {
	return iterator(ptr_ + n);
}

VariantArray::iterator VariantArray::iterator::operator-(difference_type n) const {
	return iterator(ptr_ - n);
}

ptrdiff_t VariantArray::iterator::operator-(const iterator& other) const {
	return ptr_ - other.ptr_;
}

Variant& VariantArray::iterator::operator[](difference_type n) const {
	return ptr_[n];
}

bool VariantArray::iterator::operator==(const iterator& other) const {
	return ptr_ == other.ptr_;
}

bool VariantArray::iterator::operator!=(const iterator& other) const {
	return ptr_ != other.ptr_;
}

bool VariantArray::iterator::operator<(const iterator& other) const {
	return ptr_ < other.ptr_;
}

bool VariantArray::iterator::operator<=(const iterator& other) const {
	return ptr_ <= other.ptr_;
}

bool VariantArray::iterator::operator>(const iterator& other) const {
	return ptr_ > other.ptr_;
}

bool VariantArray::iterator::operator>=(const iterator& other) const {
	return ptr_ >= other.ptr_;
}

// const_iterator implementations
VariantArray::const_iterator::const_iterator(const Variant* ptr) : ptr_(ptr) {}

VariantArray::const_iterator::const_iterator(const iterator& it) : ptr_(&(*it)) {}

const Variant& VariantArray::const_iterator::operator*() const {
	return *ptr_;
}
const Variant* VariantArray::const_iterator::operator->() const {
	return ptr_;
}

VariantArray::const_iterator& VariantArray::const_iterator::operator++() {
	++ptr_;
	return *this;
}

VariantArray::const_iterator VariantArray::const_iterator::operator++(int) {
	const_iterator tmp = *this;
	++ptr_;
	return tmp;
}

VariantArray::const_iterator& VariantArray::const_iterator::operator--() {
	--ptr_;
	return *this;
}

VariantArray::const_iterator VariantArray::const_iterator::operator--(int) {
	const_iterator tmp = *this;
	--ptr_;
	return tmp;
}

VariantArray::const_iterator& VariantArray::const_iterator::operator+=(difference_type n) {
	ptr_ += n;
	return *this;
}

VariantArray::const_iterator& VariantArray::const_iterator::operator-=(difference_type n) {
	ptr_ -= n;
	return *this;
}

VariantArray::const_iterator VariantArray::const_iterator::operator+(difference_type n) const {
	return const_iterator(ptr_ + n);
}

VariantArray::const_iterator VariantArray::const_iterator::operator-(difference_type n) const {
	return const_iterator(ptr_ - n);
}

ptrdiff_t VariantArray::const_iterator::operator-(const const_iterator& other) const {
	return ptr_ - other.ptr_;
}

const Variant& VariantArray::const_iterator::operator[](difference_type n) const {
	return ptr_[n];
}

bool VariantArray::const_iterator::operator==(const const_iterator& other) const {
	return ptr_ == other.ptr_;
}

bool VariantArray::const_iterator::operator!=(const const_iterator& other) const {
	return ptr_ != other.ptr_;
}

bool VariantArray::const_iterator::operator<(const const_iterator& other) const {
	return ptr_ < other.ptr_;
}

bool VariantArray::const_iterator::operator<=(const const_iterator& other) const {
	return ptr_ <= other.ptr_;
}

bool VariantArray::const_iterator::operator>(const const_iterator& other) const {
	return ptr_ > other.ptr_;
}

bool VariantArray::const_iterator::operator>=(const const_iterator& other) const {
	return ptr_ >= other.ptr_;
}

} // namespace feather
