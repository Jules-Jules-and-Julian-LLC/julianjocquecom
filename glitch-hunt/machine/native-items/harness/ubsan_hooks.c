/* Our own UBSan report handlers: record file:line + offending value and keep running
 * (the console would keep running too). Game objects are compiled with
 * -fsanitize=bounds-strict,shift,integer-divide-by-zero; libubsan itself is not linked. */
#include "hits.h"
struct SrcLoc { const char* file; unsigned line, col; };
struct TypeDesc { unsigned short kind, info; char name[1]; };
struct OobData { struct SrcLoc loc; struct TypeDesc* arr; struct TypeDesc* idx; };
struct ShiftData { struct SrcLoc loc; struct TypeDesc* lhs; struct TypeDesc* rhs; };
struct OvfData { struct SrcLoc loc; struct TypeDesc* ty; };

void __ubsan_handle_out_of_bounds(struct OobData* d, unsigned long index) {
    Hit_Record(HIT_OOB, d->loc.file, d->loc.line, d->loc.col, (long)index, d->arr->name);
}
void __ubsan_handle_out_of_bounds_abort(struct OobData* d, unsigned long index) { __ubsan_handle_out_of_bounds(d, index); }
void __ubsan_handle_shift_out_of_bounds(struct ShiftData* d, unsigned long lhs, unsigned long rhs) {
    Hit_Record(HIT_SHIFT, d->loc.file, d->loc.line, d->loc.col, (long)rhs, d->lhs->name);
}
void __ubsan_handle_divrem_overflow(struct OvfData* d, unsigned long lhs, unsigned long rhs) {
    Hit_Record(HIT_DIV, d->loc.file, d->loc.line, d->loc.col, (long)rhs, d->ty->name);
}
void __ubsan_handle_pointer_overflow(void* d, unsigned long a, unsigned long b) {}
void __ubsan_handle_type_mismatch_v1(void* d, unsigned long p) {}
void __ubsan_handle_builtin_unreachable(void* d) {}
