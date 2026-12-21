module;

export module feather.volcano_renderer:byte_utils;

import std;
import :base_types;

export namespace feather {
namespace byte_utils {

template<class T> requires std::contiguous_iterator<typename T::iterator>
u32 size_of(const T& span)
{
    return std::span{ span.begin(), span.end() }.size_bytes();
}

template<class T>
u32 size_of(const T&)
{
    return static_cast<u32>(sizeof(T));
}

template<class T>
u32 size_of()
{
    return static_cast<u32>(sizeof(T));
}

template<class T>
std::span<const std::byte> as_bytes(const T& object)
{
    return std::as_bytes(std::span{ &object, 1 });
}

template<class T> requires std::contiguous_iterator<typename T::iterator>
std::span<const std::byte> as_bytes(const T& object)
{
    return std::as_bytes(std::span{ object.begin(), object.end() });
}

template<class T>
std::vector<std::byte> ToBytes(const T& object)
{
    std::span span = as_bytes(object);
    return { span.begin(), span.end() };
}

}

}
