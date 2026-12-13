/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef RUFFLE_AVM1_H
#define RUFFLE_AVM1_H
#include <stddef.h>
#include <stdint.h>
#define RUFFLE_AVM1_STACK 64
#define RUFFLE_AVM1_VARS 24
#define RUFFLE_AVM1_CONSTS 64
#define RUFFLE_AVM1_ARENA 768
enum ruffle_avm1_type { AVM1_UNDEFINED, AVM1_NUMBER, AVM1_BOOLEAN, AVM1_STRING, AVM1_NULL };
struct ruffle_avm1_value { uint8_t type; double number; const char *string; };
struct ruffle_avm1_var { char name[40]; struct ruffle_avm1_value value; };
struct ruffle_avm1 {
 struct ruffle_avm1_value stack[RUFFLE_AVM1_STACK];
 struct ruffle_avm1_var vars[RUFFLE_AVM1_VARS];
 const char *constants[RUFFLE_AVM1_CONSTS];
 char arena[RUFFLE_AVM1_ARENA];
 uint16_t sp, var_count, constant_count, arena_used;
 uint32_t instructions;
 int stopped, playing, frame_delta, error;
};
void ruffle_avm1_init(struct ruffle_avm1 *vm);
int ruffle_avm1_execute(struct ruffle_avm1 *vm, const uint8_t *code, size_t size);
#endif
