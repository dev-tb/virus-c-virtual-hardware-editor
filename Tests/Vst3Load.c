// Native loader smoke test. Does not create an editor or emulate a DAW.
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

int main (int argc, char** argv)
{
    if (argc != 2) return EXIT_FAILURE;
    void* module = dlopen (argv[1], RTLD_NOW | RTLD_LOCAL);
    if (module == NULL)
    {
        fprintf (stderr, "%s\n", dlerror());
        return EXIT_FAILURE;
    }
    const char* symbols[] = {
#if defined (__APPLE__)
        "bundleEntry", "bundleExit",
#else
        "ModuleEntry", "ModuleExit",
#endif
        "GetPluginFactory"
    };
    int result = EXIT_SUCCESS;
    for (size_t i = 0; i < sizeof symbols / sizeof symbols[0]; ++i)
    {
        if (dlsym (module, symbols[i]) == NULL)
        {
            fprintf (stderr, "Missing VST3 export %s\n", symbols[i]);
            result = EXIT_FAILURE;
        }
    }
    if (dlclose (module) != 0) return EXIT_FAILURE;
    return result;
}
