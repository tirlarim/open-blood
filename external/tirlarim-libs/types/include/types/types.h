#pragma once

#if defined(__METAL_VERSION__)
  #include <metal_stdlib>
#else
  #ifdef __cplusplus
    #include <cstdint>
    #include <cstddef>
    #include <memory>
  #else
    #include <stdint.h>
    #include <stddef.h>
  #endif
#endif

//------------------------------------------------------------------------------
// Detect C++23 fixed-width floats in std namespace
//------------------------------------------------------------------------------
#if defined(__cplusplus) && !defined(__METAL_VERSION__)
#  if defined(__has_include) && __has_include(<stdfloat>)
#    include <stdfloat>
#    define HAVE_STDFLOAT_TYPES 1
#  endif
#endif

// clang-format off

// Unsigned types
#ifdef __METAL_VERSION__
typedef uchar  u8;
typedef ushort u16;
typedef uint   u32;
typedef ulong  u64;

typedef char   i8;
typedef short  i16;
typedef int    i32;
typedef long   i64;
#else
typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

// Signed types
typedef int8_t   i8;
typedef int16_t  i16;
typedef int32_t  i32;
typedef int64_t  i64;
#endif

// Floating-point types with fixed width when available, else fall back
#ifdef __METAL_VERSION__
  typedef float  f32;
  typedef float  f64;
#else
  #if defined(HAVE_STDFLOAT_TYPES) && defined(__STDCPP_FLOAT32_T__)
    typedef std::float32_t f32;
  #else
    typedef float f32;
  #endif
  #if defined(HAVE_STDFLOAT_TYPES) && defined(__STDCPP_FLOAT64_T__)
    typedef std::float64_t f64;
  #else
    typedef double f64;
  #endif
#endif

  // 128-bit integer types (if supported by the compiler)
#if defined(__SIZEOF_INT128__) && __SIZEOF_INT128__ == 16
  typedef __int128           i128;
  typedef unsigned __int128  u128;
#endif

#ifdef __METAL_VERSION__
  typedef ulong usize;
  typedef long  isize;
#elif defined(__cplusplus)
  // Platform-dependent types
  typedef std::size_t usize;
#else
  typedef size_t      usize;
#endif

#if !defined(__METAL_VERSION__) && defined(_MSC_VER)
  #include <BaseTsd.h>
  typedef SSIZE_T    ssize_t;
  typedef ssize_t    isize;
#elif !defined(__METAL_VERSION__)
  #ifdef __cplusplus
    #include <iterator>
    typedef ssize_t  isize;
  #else
    #include <sys/types.h>
    typedef ssize_t  isize;
  #endif
#endif

//------------------------------------------------------------------------------
// New C++23 floating-point types (when <stdfloat> is available)
//------------------------------------------------------------------------------
#ifdef __METAL_VERSION__
  typedef half f16; // half-precision
#elif defined(HAVE_STDFLOAT_TYPES)
  #if defined(__STDCPP_FLOAT16_T__)
    typedef std::float16_t   f16;   // half-precision
  #endif
  #if defined(__STDCPP_BFLOAT16_T__)
    typedef std::bfloat16_t  bf16;  // brain float
  #endif
  #if defined(__STDCPP_FLOAT128_T__)
    typedef std::float128_t  f128;  // quad-precision
  #endif
  #if defined(__STDCPP_FLOAT32X_T__)
    typedef std::float32x_t  f32x;  // ≥32-bit
  #endif
  #if defined(__STDCPP_FLOAT64X_T__)
    typedef std::float64x_t  f64x;  // ≥64-bit
  #endif
  #if defined(__STDCPP_FLOAT128X_T__)
    typedef std::float128x_t f128x; // ≥128-bit
  #endif
#endif

// Vectors
#ifdef __METAL_VERSION__
typedef metal::float2  v2f32;
typedef metal::float2  v2f64;
typedef metal::char2   v2i8;
typedef metal::short2  v2i16;
typedef metal::int2    v2i32;
typedef metal::long2   v2i64;
typedef metal::uchar2  v2u8;
typedef metal::ushort2 v2u16;
typedef metal::uint2   v2u32;
typedef metal::ulong2  v2u64;

typedef metal::float3  v3f32;
typedef metal::float3  v3f64;
typedef metal::char3   v3i8;
typedef metal::short3  v3i16;
typedef metal::int3    v3i32;
typedef metal::long3   v3i64;
typedef metal::uchar3  v3u8;
typedef metal::ushort3 v3u16;
typedef metal::uint3   v3u32;
typedef metal::ulong3  v3u64;

typedef metal::float4  v4f32;
typedef metal::float4  v4f64;
typedef metal::char4   v4i8;
typedef metal::short4  v4i16;
typedef metal::int4    v4i32;
typedef metal::long4   v4i64;
typedef metal::uchar4  v4u8;
typedef metal::ushort4 v4u16;
typedef metal::uint4   v4u32;
typedef metal::ulong4  v4u64;

typedef metal::half2 v2f16;
typedef metal::half3 v3f16;
typedef metal::half4 v4f16;
#else
typedef struct v2f32_s { f32 x, y; } v2f32;
typedef struct v2f64_s { f64 x, y; } v2f64;
typedef struct v2i8_s  { i8  x, y; } v2i8;
typedef struct v2i16_s { i16 x, y; } v2i16;
typedef struct v2i32_s { i32 x, y; } v2i32;
typedef struct v2i64_s { i64 x, y; } v2i64;
typedef struct v2u8_s  { u8  x, y; } v2u8;
typedef struct v2u16_s { u16 x, y; } v2u16;
typedef struct v2u32_s { u32 x, y; } v2u32;
typedef struct v2u64_s { u64 x, y; } v2u64;

typedef struct v3f32_s { f32 x, y, z; } v3f32;
typedef struct v3f64_s { f64 x, y, z; } v3f64;
typedef struct v3i8_s  { i8  x, y, z; } v3i8;
typedef struct v3i16_s { i16 x, y, z; } v3i16;
typedef struct v3i32_s { i32 x, y, z; } v3i32;
typedef struct v3i64_s { i64 x, y, z; } v3i64;
typedef struct v3u8_s  { u8  x, y, z; } v3u8;
typedef struct v3u16_s { u16 x, y, z; } v3u16;
typedef struct v3u32_s { u32 x, y, z; } v3u32;
typedef struct v3u64_s { u64 x, y, z; } v3u64;

typedef struct v4f32_s { f32 x, y, z, w; } v4f32;
typedef struct v4f64_s { f64 x, y, z, w; } v4f64;
typedef struct v4i8_s  { i8  x, y, z, w; } v4i8;
typedef struct v4i16_s { i16 x, y, z, w; } v4i16;
typedef struct v4i32_s { i32 x, y, z, w; } v4i32;
typedef struct v4i64_s { i64 x, y, z, w; } v4i64;
typedef struct v4u8_s  { u8  x, y, z, w; } v4u8;
typedef struct v4u16_s { u16 x, y, z, w; } v4u16;
typedef struct v4u32_s { u32 x, y, z, w; } v4u32;
typedef struct v4u64_s { u64 x, y, z, w; } v4u64;

  #if defined(HAVE_STDFLOAT_TYPES) && defined(__STDCPP_FLOAT16_T__)
typedef struct v2f16_s { f16 x, y; } v2f16;
typedef struct v3f16_s { f16 x, y, z; } v3f16;
typedef struct v4f16_s { f16 x, y, z, w; } v4f16;
  #endif
#endif

// Canonical vector aliases: <scalar>x<width>
typedef v2f32 f32x2;
typedef v3f32 f32x3;
typedef v4f32 f32x4;
typedef v2f64 f64x2;
typedef v3f64 f64x3;
typedef v4f64 f64x4;

typedef v2i8  i8x2;
typedef v3i8  i8x3;
typedef v4i8  i8x4;
typedef v2i16 i16x2;
typedef v3i16 i16x3;
typedef v4i16 i16x4;
typedef v2i32 i32x2;
typedef v3i32 i32x3;
typedef v4i32 i32x4;
typedef v2i64 i64x2;
typedef v3i64 i64x3;
typedef v4i64 i64x4;

typedef v2u8  u8x2;
typedef v3u8  u8x3;
typedef v4u8  u8x4;
typedef v2u16 u16x2;
typedef v3u16 u16x3;
typedef v4u16 u16x4;
typedef v2u32 u32x2;
typedef v3u32 u32x3;
typedef v4u32 u32x4;
typedef v2u64 u64x2;
typedef v3u64 u64x3;
typedef v4u64 u64x4;

#if defined(__METAL_VERSION__) || (defined(HAVE_STDFLOAT_TYPES) && defined(__STDCPP_FLOAT16_T__))
typedef v2f16 f16x2;
typedef v3f16 f16x3;
typedef v4f16 f16x4;
#endif

// Canonical matrix aliases (Metal only): <scalar>x<columns>x<rows>
#ifdef __METAL_VERSION__
typedef metal::half2x2  f16x2x2;
typedef metal::half2x3  f16x2x3;
typedef metal::half2x4  f16x2x4;
typedef metal::half3x2  f16x3x2;
typedef metal::half3x3  f16x3x3;
typedef metal::half3x4  f16x3x4;
typedef metal::half4x2  f16x4x2;
typedef metal::half4x3  f16x4x3;
typedef metal::half4x4  f16x4x4;

typedef metal::float2x2 f32x2x2;
typedef metal::float2x3 f32x2x3;
typedef metal::float2x4 f32x2x4;
typedef metal::float3x2 f32x3x2;
typedef metal::float3x3 f32x3x3;
typedef metal::float3x4 f32x3x4;
typedef metal::float4x2 f32x4x2;
typedef metal::float4x3 f32x4x3;
typedef metal::float4x4 f32x4x4;
#endif

// Custom types
typedef union bit2char_u {
  char character;
  struct bit_s {
    u8 b8 : 1;
    u8 b7 : 1;
    u8 b6 : 1;
    u8 b5 : 1;
    u8 b4 : 1;
    u8 b3 : 1;
    u8 b2 : 1;
    u8 b1 : 1;
  } bit;
} bit2char;

#if defined(__cplusplus) && !defined(__METAL_VERSION__)

//------------------------------------------------------------------------------
// C++ aliases for smart pointers
//------------------------------------------------------------------------------

template <class T, class D = std::default_delete<T>>
using uPtr = std::unique_ptr<T, D>;

template <class T>
using sPtr = std::shared_ptr<T>;

template <class T>
using wPtr = std::weak_ptr<T>;

//------------------------------------------------------------------------------
// Optional: ban references early (avoids weird types like shared_ptr<T&>)
//------------------------------------------------------------------------------
template <class T>
using uPtrT = uPtr<std::remove_reference_t<T>>; // if you want auto-sanitization

template <class T>
using sPtrT = sPtr<std::remove_reference_t<T>>;

template <class T>
using wPtrT = wPtr<std::remove_reference_t<T>>;

//------------------------------------------------------------------------------
// Factories (so call sites stay consistent)
//------------------------------------------------------------------------------

template <class T, class... Args>
[[nodiscard]] inline uPtr<T> make_uPtr(Args&&... args) {
  return std::make_unique<T>(std::forward<Args>(args)...);
}

template <class T, class... Args>
[[nodiscard]] inline sPtr<T> make_sPtr(Args&&... args) {
  return std::make_shared<T>(std::forward<Args>(args)...);
}
#endif

// clang-format on
