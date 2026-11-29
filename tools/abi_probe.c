/* abi_probe — prove the ABI can be bound to the way a .NET DllImport binds to it: by NAME, at RUN TIME, out of a shared
   object. A statically linked test cannot show this, because a static link resolves symbols the linker can see; a P/Invoke
   call resolves them from the dynamic symbol table of a file, which is a different question about the same code.

   dlsym returns void *, and casting that straight to a function pointer is the undocumented extension every tutorial uses.
   memcpy into a correctly typed variable is the standard's answer and keeps this file clean under -pedantic. */
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#define SYM(h, name, var)                        \
    do {                                         \
        void *p_ = dlsym((h), (name));           \
        if (!p_) { printf("abi_probe: no %s\n", (name)); return 2; } \
        memcpy(&(var), &p_, sizeof(p_));          \
    } while (0)

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "./libwu3d.so";
    void *h = dlopen(path, RTLD_NOW);
    if (!h) { printf("abi_probe: dlopen %s failed: %s\n", path, dlerror()); return 1; }

    void *(*p_new)(int, int) = NULL;
    void  (*p_free)(void *) = NULL;
    int   (*p_prim)(void *, const char *, const char *, float, float, float, float, float, float, int, int, int) = NULL;
    SYM(h, "wu_new", p_new);
    SYM(h, "wu_free", p_free);
    SYM(h, "wu_prim", p_prim);

    void *e = p_new(64, 64);
    if (!e) { printf("abi_probe: wu_new returned NULL\n"); return 3; }
    int made = p_prim(e, "box", "probe", 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 200, 80, 80);
    p_free(e);

    printf("abi_probe: dlopen + dlsym wu_new/wu_prim/wu_free -> prim %d\n", made);
    dlclose(h);
    return made ? 0 : 4;
}
