/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_ABC_H
#define RUFFLE_ABC_H
#include <stddef.h>
#include <stdint.h>
#define RUFFLE_ABC_MAX_METHODS 64
#define RUFFLE_ABC_MAX_STRINGS 64
#define RUFFLE_ABC_STRING_BYTES 128
struct ruffle_avm2_value { uint8_t type; double number; const char *string; };
struct ruffle_avm2_result { struct ruffle_avm2_value value; char arena[2048]; uint16_t arena_used; };
struct ruffle_abc_method { const uint8_t *code; uint32_t code_length; uint32_t max_stack, local_count; };
struct ruffle_abc_info {
 uint16_t minor_version, major_version;
 uint32_t int_count, uint32_count, double_count, string_count, method_count, class_count, script_count;
 int32_t integers[64];
 uint32_t uints[64];
 double doubles[64];\n char strings[RUFFLE_ABC_MAX_STRINGS][RUFFLE_ABC_STRING_BYTES];
 struct ruffle_abc_method methods[RUFFLE_ABC_MAX_METHODS];
 uint32_t body_count;
};
int ruffle_abc_parse(const uint8_t *data,size_t size,struct ruffle_abc_info *out);
int ruffle_avm2_execute(const struct ruffle_abc_info *abc,uint32_t method,struct ruffle_avm2_result *result);\nint ruffle_avm2_execute_numeric(const struct ruffle_abc_info *abc,uint32_t method,double *result);
#endif
