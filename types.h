

#ifndef _TYPES_H
#define _TYPES_H

#include <stdint.h>

typedef uint8_t		u8;
typedef int8_t		s8;
typedef uint16_t	u16;
typedef int16_t		s16;
typedef uint32_t	u32;
typedef int32_t		s32;

/* Use pragma pack for struct packing - works on both GCC and MSVC */
#define PACK_START  _Pragma("pack(push, 1)")
#define PACK_END    _Pragma("pack(pop)")

#endif
