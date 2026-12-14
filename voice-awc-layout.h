#pragma once
#include <stdint.h>
#include <stddef.h>
static inline uint32_t awc_le32(const uint8_t *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static inline int awc_layout(const uint8_t *p,size_t n,uint32_t *count,uint32_t *size,uint32_t *table){
 if(n<16||awc_le32(p)!=0x54414441u)return 0;
 uint32_t flags=(uint32_t)p[6]|((uint32_t)p[7]<<8),c=awc_le32(p+8),sz=awc_le32(p+12);
 if(!c||c>4096||sz<16||sz>262144)return 0;
 uint32_t at=16;if(flags&64)at+=4;if(flags&1)at+=2*c;if(flags&32)at+=4*c+4;
 if(at>sz||4*c>sz-at)return 0;
 *count=c;*size=sz;*table=at;return 1;
}
