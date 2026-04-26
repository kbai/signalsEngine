// Minimal stub implementation of KDB+ client symbols.
//
// This is intended to make the project link in environments where the
// proprietary KDB+ client object/library (often shipped as c.o / c.c) is
// not available. The stubs are NOT functional; they only satisfy the linker.

// k.h expects KXVER to be defined by users.
#ifndef KXVER
#define KXVER 3
#endif

extern "C" {
#include <k.h>
}

extern "C" {

I khp(S, I) { return -1; }
I khpu(S, I, S) { return -1; }
I khpun(S, I, S, I) { return -1; }

V kclose(I) {}

K k(I, S, ...) { return (K)0; }

K ktn(I, J) { return (K)0; }
K ks(S) { return (K)0; }
S ss(S s) { return s; }
S sn(S s, I) { return s; }

K xD(K, K) { return (K)0; }

V r0(K) {}
K r1(K x) { return x; }

}
