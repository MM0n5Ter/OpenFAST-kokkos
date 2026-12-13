// SPDX-License-Identifier: Apache-2.0
#ifndef OPENFAST_AA_NATIVE_C_H
#define OPENFAST_AA_NATIVE_C_H
#include <stdint.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// Explicit host descriptor; no whole Fortran derived type crosses this ABI.
typedef struct {
 void *data;
 int64_t shape[4],lower[4],bytes,element_bytes;
 int32_t rank,allocated;
 char name[64];
} AA_NativeField;
typedef struct {
 int32_t number,first,last,lower,upper,j,k,m;
} AA_NativeVariable;
int aa_native_variable(void* context,int32_t output,int32_t unpack,const AA_NativeVariable* variable,
 double* values,int64_t count,char* message,size_t capacity);
int aa_native_field_name(int32_t output,int32_t number,char* name,size_t capacity);
void* aa_native_create(void);
void aa_native_release(void* context);
int aa_native_import(void* context,int32_t type,const AA_NativeField* field,char* message,size_t capacity);
int aa_native_field(void* context,int32_t type,const char* name,AA_NativeField* field,char* message,size_t capacity);
int aa_native_copy(void* source,void* destination,int32_t type,char* message,size_t capacity);
int aa_native_destroy(void* context,int32_t type,char* message,size_t capacity);
int aa_native_pack(void* context,int32_t type,void** bytes,int64_t* length,char* message,size_t capacity);
int aa_native_unpack(void* context,int32_t type,const void* bytes,int64_t length,char* message,size_t capacity);
int aa_native_airfoil(void* context,int32_t index,int32_t tables,int32_t coordinate_count,int32_t array_count,
 const double* x,const double* y,double stall,const char* bl_file,char* message,size_t capacity);
// Operations 1=Init, 2=CalcOutput, 3=UpdateStates, 4=End; 5=CalcOutput without file writing.
int aa_native_run(void* context,int32_t operation,double time,int32_t step,double interval,char* message,size_t capacity);
#ifdef __cplusplus
}
#endif
#endif
