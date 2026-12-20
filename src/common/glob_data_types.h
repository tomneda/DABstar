#pragma once

#include <cstddef> // std::size_t, std::ptrdiff_t (libc++ of macOS does not include it via <cstdint>)
#include <cstdint>

// use the nice short type definitions from Rust
using i8  = std::int8_t;
using i16 = std::int16_t;
using i32 = std::int32_t;
using i64 = std::int64_t;

using u8  = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

using f32 = float;
using f64 = double;

#ifdef _WIN32 // see issue https://github.com/tomneda/DABstar/issues/99
using isize = ptrdiff_t;
using usize = size_t;
#else
using isize = std::ptrdiff_t;
using usize = std::size_t;
#endif
