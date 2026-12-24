#ifndef HITS_H
#define HITS_H
enum { HIT_OOB, HIT_SHIFT, HIT_DIV, HIT_INVARIANT };
void Hit_Record(int kind, const char* file, unsigned line, unsigned col, long value, const char* what);
#endif
