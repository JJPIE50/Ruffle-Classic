/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_AVM1_H
#define RUFFLE_AVM1_H
#include <stddef.h>
#include <stdint.h>
#define RUFFLE_AVM1_STACK 64
#define RUFFLE_AVM1_VARS 24
#define RUFFLE_AVM1_CONSTS 64
#define RUFFLE_AVM1_ARENA 768
#define RUFFLE_AVM1_OBJECTS 24
#define RUFFLE_AVM1_PROPS 12
#define RUFFLE_AVM1_ARRAY_ITEMS 32
#define RUFFLE_AVM1_FUNCTIONS 16
#define RUFFLE_AVM1_PARAMS 8
#define RUFFLE_AVM1_FRAMES 8
#define RUFFLE_AVM1_TIMERS 8
#define RUFFLE_AVM1_LOCALS 16
enum ruffle_avm1_type { AVM1_UNDEFINED, AVM1_NUMBER, AVM1_BOOLEAN, AVM1_STRING, AVM1_NULL, AVM1_OBJECT, AVM1_ARRAY, AVM1_FUNCTION };
struct ruffle_avm1_value { uint8_t type; double number; const char *string; };
struct ruffle_avm1_var { char name[40]; struct ruffle_avm1_value value; };
struct ruffle_avm1_property { char name[32]; struct ruffle_avm1_value value; };
struct ruffle_avm1_object {
 uint8_t used, is_array;
 uint16_t property_count, item_count;
 char class_name[24];
 struct ruffle_avm1_property properties[RUFFLE_AVM1_PROPS];
 struct ruffle_avm1_value items[RUFFLE_AVM1_ARRAY_ITEMS];
};
struct ruffle_avm1_function {
 char name[40];
 char parameters[RUFFLE_AVM1_PARAMS][32];
 uint8_t parameter_count;
 const uint8_t *code;
 uint16_t code_size;
};
struct ruffle_avm1_scope { struct ruffle_avm1_var vars[RUFFLE_AVM1_LOCALS]; uint16_t var_count; };
struct ruffle_avm1_timer {
 uint32_t id,delay,elapsed;
 uint8_t active,repeat,function_index,argument_count;
 struct ruffle_avm1_value arguments[RUFFLE_AVM1_PARAMS];
};
struct ruffle_avm1 {
 struct ruffle_avm1_value stack[RUFFLE_AVM1_STACK];
 struct ruffle_avm1_var vars[RUFFLE_AVM1_VARS];
 struct ruffle_avm1_object objects[RUFFLE_AVM1_OBJECTS];
 struct ruffle_avm1_function functions[RUFFLE_AVM1_FUNCTIONS];
 struct ruffle_avm1_timer timers[RUFFLE_AVM1_TIMERS];
 struct ruffle_avm1_scope frames[RUFFLE_AVM1_FRAMES];
 const char *constants[RUFFLE_AVM1_CONSTS];
 char arena[RUFFLE_AVM1_ARENA];
 char last_trace[128];
 uint16_t sp, var_count, constant_count, arena_used;
 uint16_t function_count, frame_count;
 uint32_t instructions,elapsed_ms,next_timer_id;
 int stopped, playing, frame_delta, error;
 struct ruffle_avm1_value return_value;
};
void ruffle_avm1_init(struct ruffle_avm1 *vm);
int ruffle_avm1_execute(struct ruffle_avm1 *vm, const uint8_t *code, size_t size);
void ruffle_avm1_advance_time(struct ruffle_avm1 *vm,uint32_t elapsed_ms);
#endif
