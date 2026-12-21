#ifndef TAPESISTER_MATRIX_MODULATION_H
#define TAPESISTER_MATRIX_MODULATION_H
#include "tapesister/routing_matrix.h"
/* Missing/replaced identities remain inert and visible for repair/undo. */
/* Bind resolves patch metadata on the control thread. Matching is lock-free. */
int ts_mod_bind(const TsMatrixEffectControls *,TsModMap *);
int ts_mod_matches(const TsMatrixEffectControls *,const TsModMap *);
int ts_mod_target(const TsMatrixControls *c,const TsModMap *m);
int ts_mod_field_available(const TsMatrixEffectControls *c,uint32_t child,unsigned field);
unsigned ts_mod_target_type(const TsMatrixEffectControls *c,uint32_t child);
void ts_mod_parameter_name(const TsMatrixEffectControls *c,uint32_t child,unsigned field,char *text,size_t size);
void ts_mod_parameter_value(const TsMatrixEffectControls *c,uint32_t child,unsigned field,float value,char *text,size_t size);
float ts_mod_parameter_normalized(const TsMatrixEffectControls *c,const TsModMap *map);
int ts_mod_apply(TsMatrixEffectControls *c,const TsModMap *map,float value);
int ts_mod_schedule(const TsMatrixControls *c,int *order);
int ts_mod_order(const TsMatrixControls *c,unsigned char *order);
int ts_mod_can_connect(const TsMatrixControls *c,uint32_t source,uint32_t target);
int ts_mod_assignments_valid(const TsMatrixControls *c);
#endif
