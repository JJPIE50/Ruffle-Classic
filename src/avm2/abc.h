/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_ABC_H
#define RUFFLE_ABC_H
#include <stddef.h>
#include <stdint.h>
#define RUFFLE_ABC_MAX_METHODS 64
#define RUFFLE_ABC_MAX_SCRIPTS 64
#define RUFFLE_ABC_MAX_STRINGS 64
#define RUFFLE_ABC_STRING_BYTES 128
#define RUFFLE_AVM2_MAX_OBJECTS 12
#define RUFFLE_AVM2_MAX_PROPERTIES 16
#define RUFFLE_AVM2_MAX_ITEMS 32
struct ruffle_avm2_value { uint8_t type; double number; const char *string; };
struct ruffle_avm2_property { const char *name; struct ruffle_avm2_value value; };
struct ruffle_avm2_object {
 uint8_t kind, property_count;
 uint16_t item_count;
 struct ruffle_avm2_value items[RUFFLE_AVM2_MAX_ITEMS];
 struct ruffle_avm2_property properties[RUFFLE_AVM2_MAX_PROPERTIES];
};
struct ruffle_avm2_result {
 struct ruffle_avm2_value value;
 char arena[2048];
 char last_trace[128];
 uint32_t random_state;
 uint16_t arena_used;
 uint8_t object_count;
 struct ruffle_avm2_object objects[RUFFLE_AVM2_MAX_OBJECTS];
};
struct ruffle_abc_method { const uint8_t *code; uint32_t code_length; uint32_t max_stack, local_count; };
struct ruffle_abc_info {
 uint16_t minor_version, major_version;
 uint32_t int_count, uint32_count, double_count, string_count, multiname_count, method_count, class_count, script_count;
 int32_t integers[64];
 uint32_t uints[64];
 double doubles[64];
 char strings[RUFFLE_ABC_MAX_STRINGS][RUFFLE_ABC_STRING_BYTES];
 uint32_t multiname_string[64];
 uint32_t script_init[RUFFLE_ABC_MAX_SCRIPTS];
 uint16_t method_param_count[RUFFLE_ABC_MAX_METHODS];
 struct ruffle_abc_method methods[RUFFLE_ABC_MAX_METHODS];
 uint32_t body_count;
};
int ruffle_abc_parse(const uint8_t *data,size_t size,struct ruffle_abc_info *out);
int ruffle_avm2_execute(const struct ruffle_abc_info *abc,uint32_t method,struct ruffle_avm2_result *result);
int ruffle_avm2_execute_scripts(const struct ruffle_abc_info *abc,struct ruffle_avm2_result *result);
int ruffle_avm2_execute_numeric(const struct ruffle_abc_info *abc,uint32_t method,double *result);
#endif
