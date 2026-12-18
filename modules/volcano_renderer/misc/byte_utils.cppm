module;

export module feather.volcano_renderer:byte_utils;

import std;
import :base_types;

export namespace feather {

template<class T> requires std::contiguous_iterator<typename T::iterator>
u32 SizeOf(const T& span)
{
    return std::span{ span.begin(), span.end() }.size_bytes();
}

template<class T>
u32 SizeOf(const T&)
{
    return static_cast<u32>(sizeof(T));
}

template<class T>
u32 SizeOf()
{
    return static_cast<u32>(sizeof(T));
}

template<class T>
std::span<const std::byte> AsBytes(const T& object)
{
    return std::as_bytes(std::span{ &object, 1 });
}

template<class T> requires std::contiguous_iterator<typename T::iterator>
std::span<const std::byte> AsBytes(const T& object)
{
    return std::as_bytes(std::span{ object.begin(), object.end() });
}

template<class T>
std::vector<std::byte> ToBytes(const T& object)
{
    std::span span = AsBytes(object);
    return { span.begin(), span.end() };
}

}
