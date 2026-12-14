/* SPDX-License-Identifier: GPL-3.0-only */
#include "abc.h"
#include <string.h>
#include <math.h>

struct reader { const uint8_t *p; size_t n, at; };

static int read8(struct reader *r, uint8_t *v)
{
    if (r->at >= r->n) return -1;
    *v = r->p[r->at++];
    return 0;
}
static int read16(struct reader *r, uint16_t *v)
{
    uint8_t a, b;
    if (read8(r, &a) || read8(r, &b)) return -1;
    *v = (uint16_t)(a | ((uint16_t)b << 8));
    return 0;
}
static int read_u30(struct reader *r, uint32_t *v)
{
    uint32_t x = 0;
    unsigned i;
    uint8_t b;
    for (i = 0; i < 5; ++i) {
        if (read8(r, &b)) return -1;
        if (i == 4 && (b & 0xfc)) return -1;
        x |= (uint32_t)(b & 0x7f) << (7u * i);
        if (!(b & 0x80)) { *v = x; return 0; }
    }
    return -1;
}
static int read_s32(struct reader *r, int32_t *v)
{
    uint32_t x = 0;
    unsigned shift = 0;
    uint8_t b = 0;
    do {
        if (shift >= 35 || read8(r, &b)) return -1;
        x |= (uint32_t)(b & 0x7f) << shift;
        shift += 7;
    } while (b & 0x80);
    if (shift < 32 && (b & 0x40)) x |= (~0u << shift);
    *v = (int32_t)x;
    return 0;
}
static int skip_bytes(struct reader *r, size_t n)
{
    if (n > r->n - r->at) return -1;
    r->at += n;
    return 0;
}
static int read_traits(struct reader *r)
{
    uint32_t count, i, x, value_count, j;
    uint8_t attributes, kind;
    if (read_u30(r, &count)) return -1;
    for (i = 0; i < count; ++i) {
        if (read_u30(r, &x) || read8(r, &attributes)) return -1;
        kind = attributes & 15u;
        if (kind == 0 || kind == 6) {
            if (read_u30(r, &x) || read_u30(r, &x) ||
                read_u30(r, &value_count)) return -1;
            if (value_count && read8(r, &kind)) return -1;
        } else if (kind >= 1 && kind <= 3) {
            if (read_u30(r, &x) || read_u30(r, &x)) return -1;
        } else if (kind == 4 || kind == 5) {
            if (read_u30(r, &x) || read_u30(r, &x)) return -1;
        } else return -1;
        if (attributes & 0x40u) {
            if (read_u30(r, &value_count)) return -1;
            for (j = 0; j < value_count; ++j)
                if (read_u30(r, &x)) return -1;
        }
    }
    return 0;
}
int ruffle_abc_parse(const uint8_t *data, size_t size, struct ruffle_abc_info *out)
{
    struct reader r;
    uint32_t count, i, j, x, y, optional_count;
    uint8_t flags, kind;
    if (!data || !out || size < 4) return -1;
    memset(out, 0, sizeof(*out));
    r.p = data; r.n = size; r.at = 0;
    if (read16(&r, &out->minor_version) || read16(&r, &out->major_version)) return -1;

    if (read_u30(&r, &count)) return -1;
    out->int_count = count;
    for (i = 1; i < count; ++i) {
        int32_t value;
        if (read_s32(&r, &value)) return -1;
        if (i < 64) out->integers[i] = value;
    }
    if (read_u30(&r, &count)) return -1;
    out->uint32_count = count;
    for (i = 1; i < count; ++i) { if (read_u30(&r, &x)) return -1; if (i < 64) out->uints[i] = x; }

    if (read_u30(&r, &count)) return -1;
    out->double_count = count;
    if (count > 1) {
        if ((size_t)(count - 1u) > (r.n - r.at) / 8u) return -1;
        for (i = 1; i < count; ++i) {
            uint64_t bits = 0;
            union { uint64_t u; double d; } decoded;
            for (j = 0; j < 8; ++j)
                bits |= (uint64_t)r.p[r.at + j] << (j * 8u);
            decoded.u = bits;
            if (i < 64) out->doubles[i] = decoded.d;
            if (skip_bytes(&r, 8)) return -1;
        }
    }

    if (read_u30(&r, &count)) return -1;
    out->string_count = count;
    for (i = 1; i < count; ++i) {
        size_t keep;
        if (read_u30(&r, &x) || x > r.n - r.at) return -1;
        keep = x < RUFFLE_ABC_STRING_BYTES - 1u ? x : RUFFLE_ABC_STRING_BYTES - 1u;
        if (i < RUFFLE_ABC_MAX_STRINGS && keep)
            memcpy(out->strings[i], r.p + r.at, keep);
        if (i < RUFFLE_ABC_MAX_STRINGS)
            out->strings[i][keep] = 0;
        if (skip_bytes(&r, x)) return -1;
    }

    if (read_u30(&r, &count)) return -1;
    for (i = 1; i < count; ++i)
        if (read8(&r, &kind) || read_u30(&r, &x)) return -1;

    if (read_u30(&r, &count)) return -1;
    for (i = 1; i < count; ++i) {
        if (read_u30(&r, &x)) return -1;
        for (j = 0; j < x; ++j) if (read_u30(&r, &y)) return -1;
    }

    if (read_u30(&r, &count)) return -1;
    out->multiname_count = count;
    for (i = 1; i < count; ++i) {
        uint32_t ns, name_index;
        if (read8(&r, &kind)) return -1;
        switch (kind) {
        case 0x07: case 0x0d:
            if (read_u30(&r, &ns) || read_u30(&r, &name_index)) return -1;
            if (i < 64) out->multiname_string[i] = name_index;
            break;
        case 0x0f: case 0x10:
            if (read_u30(&r, &name_index)) return -1;
            if (i < 64) out->multiname_string[i] = name_index;
            break;
        case 0x11: case 0x12:
            break;
        case 0x09: case 0x0e:
            if (read_u30(&r, &name_index) || read_u30(&r, &ns)) return -1;
            if (i < 64) out->multiname_string[i] = name_index;
            break;
        case 0x1b: case 0x1c:
            if (read_u30(&r, &ns)) return -1;
            break;
        case 0x1d:
            if (read_u30(&r, &x) || read_u30(&r, &y)) return -1;
            for (j = 0; j < y; ++j) if (read_u30(&r, &x)) return -1;
            break;
        default:
            return -1;
        }
    }

    if (read_u30(&r, &out->method_count)) return -1;
    for (i = 0; i < out->method_count; ++i) {
        uint32_t param_count, return_type, name;
        if (read_u30(&r, &param_count) || read_u30(&r, &return_type)) return -1;
        if (i < RUFFLE_ABC_MAX_METHODS) out->method_param_count[i] = (uint16_t)(param_count > 65535u ? 65535u : param_count);
        for (j = 0; j < param_count; ++j) if (read_u30(&r, &x)) return -1;
        if (read_u30(&r, &name) || read8(&r, &flags)) return -1;
        if (flags & 0x08u) {
            if (read_u30(&r, &optional_count)) return -1;
            for (j = 0; j < optional_count; ++j)
                if (read_u30(&r, &x) || read8(&r, &kind)) return -1;
        }
        if (flags & 0x80u)
            for (j = 0; j < param_count; ++j) if (read_u30(&r, &x)) return -1;
    }

    if (read_u30(&r, &count)) return -1;
    for (i = 0; i < count; ++i) {
        uint32_t item_count;
        if (read_u30(&r, &x) || read_u30(&r, &item_count)) return -1;
        for (j = 0; j < item_count; ++j)
            if (read_u30(&r, &x) || read_u30(&r, &x)) return -1;
    }

    if (read_u30(&r, &out->class_count)) return -1;
    for (i = 0; i < out->class_count; ++i) {
        uint32_t interface_count;
        if (read_u30(&r, &x) || read_u30(&r, &x) || read8(&r, &flags)) return -1;
        if ((flags & 0x08u) && read_u30(&r, &x)) return -1;
        if (read_u30(&r, &interface_count)) return -1;
        for (j = 0; j < interface_count; ++j) if (read_u30(&r, &x)) return -1;
        if (read_u30(&r, &x) || read_traits(&r)) return -1;
    }
    for (i = 0; i < out->class_count; ++i)
        if (read_u30(&r, &x) || read_traits(&r)) return -1;

    if (read_u30(&r, &out->script_count)) return -1;
    for (i = 0; i < out->script_count; ++i) {
        if (read_u30(&r, &x) || read_traits(&r)) return -1;
        if (i < RUFFLE_ABC_MAX_SCRIPTS) out->script_init[i] = x;
    }

    if (read_u30(&r, &out->body_count)) return -1;
    for (i = 0; i < out->body_count; ++i) {
        uint32_t method, max_stack, locals, init_scope, max_scope, code_len, exceptions;
        if (read_u30(&r, &method) || read_u30(&r, &max_stack) ||
            read_u30(&r, &locals) || read_u30(&r, &init_scope) ||
            read_u30(&r, &max_scope) || read_u30(&r, &code_len) ||
            code_len > r.n - r.at) return -1;
        if (method < RUFFLE_ABC_MAX_METHODS) {
            out->methods[method].code = r.p + r.at;
            out->methods[method].code_length = code_len;
            out->methods[method].max_stack = max_stack;
            out->methods[method].local_count = locals;
        }
        if (skip_bytes(&r, code_len) || read_u30(&r, &exceptions)) return -1;
        for (j = 0; j < exceptions; ++j)
            for (x = 0; x < 5; ++x) if (read_u30(&r, &y)) return -1;
        if (read_traits(&r)) return -1;
    }
    return r.at == r.n ? 0 : -1;
}

static int read_s24(const uint8_t *p)
{
    int32_t v = (int32_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                          ((uint32_t)p[2] << 16));
    if (v & 0x800000) v |= (int32_t)0xff000000;
    return (int)v;
}
static int read_u30_code(const struct ruffle_abc_method *m,size_t *pc,uint32_t *out)
{
 uint32_t v=0;unsigned shift=0;uint8_t b;
 do{
  if(*pc>=m->code_length||shift>28)return -1;
  b=m->code[(*pc)++];v|=(uint32_t)(b&0x7fu)<<shift;shift+=7;
 }while(b&0x80u);
 *out=v;return 0;
}
int ruffle_avm2_execute_numeric(const struct ruffle_abc_info *abc,uint32_t method,double *result)
{
 const struct ruffle_abc_method*m;
 double stack[64],locals[32]={0};
 unsigned sp=0,steps=0;
 size_t pc=0;
 if(!abc||!result||method>=RUFFLE_ABC_MAX_METHODS)return -1;
 m=&abc->methods[method];if(!m->code||m->local_count>32)return -1;
 while(pc<m->code_length&&steps++<10000){
  size_t opcode_pc=pc;
  uint8_t op=m->code[pc++];
  double a,b;
  uint32_t index;
  switch(op){
  case 0x20:case 0x21:
   if(sp>=64)return -1;stack[sp++]=0;break;
  case 0x24:
   if(pc>=m->code_length||sp>=64)return -1;stack[sp++]=(int8_t)m->code[pc++];break;
  case 0x25:{
   uint32_t v;if(read_u30_code(m,&pc,&v)||sp>=64)return -1;
   stack[sp++]=(int32_t)v;break;}
  case 0x26:if(sp>=64)return -1;stack[sp++]=1;break;
  case 0x27:if(sp>=64)return -1;stack[sp++]=0;break;
  case 0x28:if(sp>=64)return -1;stack[sp++]=NAN;break;
  case 0x29:if(!sp)return -1;--sp;break;
  case 0x2a:if(!sp||sp>=64)return -1;stack[sp]=stack[sp-1];++sp;break;
  case 0x2b:if(sp<2)return -1;a=stack[sp-1];stack[sp-1]=stack[sp-2];stack[sp-2]=a;break;
  case 0x2d:case 0x2e:case 0x2f:
   if(read_u30_code(m,&pc,&index)||index>=64||sp>=64)return -1;
   if(op==0x2d){if(index>=abc->int_count)return -1;stack[sp++]=abc->integers[index];}
   else if(op==0x2e){if(index>=abc->uint32_count)return -1;stack[sp++]=abc->uints[index];}
   else{if(index>=abc->double_count)return -1;stack[sp++]=abc->doubles[index];}
   break;
  case 0x62:
   if(read_u30_code(m,&pc,&index)||index>=m->local_count||sp>=64)return -1;
   stack[sp++]=locals[index];break;
  case 0x63:
   if(read_u30_code(m,&pc,&index)||index>=m->local_count||!sp)return -1;
   locals[index]=stack[--sp];break;
  case 0xd0:case 0xd1:case 0xd2:case 0xd3:
   index=(uint32_t)(op-0xd0);if(index>=m->local_count||sp>=64)return -1;
   stack[sp++]=locals[index];break;
  case 0xd4:case 0xd5:case 0xd6:case 0xd7:
   index=(uint32_t)(op-0xd4);if(index>=m->local_count||!sp)return -1;
   locals[index]=stack[--sp];break;
  case 0x70:case 0x73:case 0x74:case 0x75:case 0x76:
   if(!sp)return -1;
   if(op==0x73)stack[sp-1]=(int32_t)stack[sp-1];
   else if(op==0x74)stack[sp-1]=(uint32_t)stack[sp-1];
   else if(op==0x75)stack[sp-1]=(double)stack[sp-1];
   else if(op==0x76)stack[sp-1]=stack[sp-1]!=0?1:0;
   break;
  case 0x80:case 0x82:
   if(read_u30_code(m,&pc,&index)||!sp)return -1;
   break;
  case 0x81:break;
  case 0x90:if(!sp)return -1;stack[sp-1]=-stack[sp-1];break;
  case 0x91:if(!sp)return -1;stack[sp-1]+=1.0;break;
  case 0x92:if(read_u30_code(m,&pc,&index)||index>=m->local_count)return -1;locals[index]+=1.0;break;
  case 0x93:if(!sp)return -1;stack[sp-1]-=1.0;break;
  case 0x94:if(read_u30_code(m,&pc,&index)||index>=m->local_count)return -1;locals[index]-=1.0;break;
  case 0x95:return -2;
  case 0x96:if(!sp)return -1;stack[sp-1]=stack[sp-1]==0?1:0;break;
  case 0x97:if(!sp)return -1;stack[sp-1]=~(int32_t)stack[sp-1];break;
  case 0xa0:case 0xa1:case 0xa2:case 0xa3:case 0xa4:
  case 0xa5:case 0xa6:case 0xa7:case 0xa8:case 0xa9:case 0xaa:
  case 0xab:case 0xac:case 0xad:case 0xae:case 0xaf:case 0xb0:
   if(sp<2)return -1;b=stack[--sp];a=stack[--sp];
   if(op==0xa0)stack[sp++]=a+b;
   else if(op==0xa1)stack[sp++]=a-b;
   else if(op==0xa2)stack[sp++]=a*b;
   else if(op==0xa3)stack[sp++]=b==0?0:a/b;
   else if(op==0xa4)stack[sp++]=b==0?0:(int32_t)a%(int32_t)b;
   else if(op==0xa5)stack[sp++]=(int32_t)a<<((uint32_t)b&31u);
   else if(op==0xa6)stack[sp++]=(int32_t)a>>((uint32_t)b&31u);
   else if(op==0xa7)stack[sp++]=(uint32_t)a>>((uint32_t)b&31u);
   else if(op==0xa8)stack[sp++]=(int32_t)a&(int32_t)b;
   else if(op==0xa9)stack[sp++]=(int32_t)a|(int32_t)b;
   else if(op==0xaa)stack[sp++]=(int32_t)a^(int32_t)b;
   else if(op==0xab||op==0xac)stack[sp++]=a==b?1:0;
   else if(op==0xad)stack[sp++]=a<b?1:0;
   else if(op==0xae)stack[sp++]=a<=b?1:0;
   else if(op==0xaf)stack[sp++]=a>b?1:0;
   else stack[sp++]=a>=b?1:0;
   break;
  case 0x10:case 0x11:case 0x12:case 0x13:case 0x14:case 0x15:
  case 0x16:case 0x17:case 0x18:case 0x19:case 0x1a:{
   int offset,take=1;
   if(pc+3>m->code_length)return -1;
   offset=read_s24(m->code+pc);pc+=3;
   if(op!=0x10){
    if(!sp)return -1;a=stack[--sp];
    if(op==0x11)take=a!=0;
    else if(op==0x12)take=a==0;
    else{
     if(!sp)return -1;b=stack[--sp];
     if(op==0x13||op==0x19)take=a==b;
     else if(op==0x14||op==0x1a)take=a!=b;
     else if(op==0x15)take=a<b;
     else if(op==0x16)take=a<=b;
     else if(op==0x17)take=a>b;
     else take=a>=b;
    }
   }
   if(take){long target=(long)pc+offset;if(target<0||(size_t)target>m->code_length)return -1;pc=(size_t)target;}
   break;}
  case 0x1b:{
   int def,offset;uint32_t cases;
   if(pc+3>m->code_length||!sp)return -1;
   def=read_s24(m->code+pc);pc+=3;
   if(read_u30_code(m,&pc,&cases)||cases>4095u||pc+(size_t)(cases+1u)*3u>m->code_length)return -1;
   index=(uint32_t)stack[--sp];offset=def;
   for(uint32_t i=0;i<=cases;i++){int v=read_s24(m->code+pc+i*3u);if(i==index)offset=v;}
   {long target=(long)opcode_pc+offset;if(target<0||(size_t)target>m->code_length)return -1;pc=(size_t)target;}
   break;}
  case 0x47:*result=0;return 0;
  case 0x48:if(!sp)return -1;*result=stack[--sp];return 0;
  default:return -2;
  }
 }
 return -1;
}
