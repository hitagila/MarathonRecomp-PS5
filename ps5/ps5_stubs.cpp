// Stand-ins for desktop-only dependencies on the PS5 build.
//
//  - nativefiledialog: no file dialogs on PS5; game files are copied to /data/marathon.
//  - UpdateChecker:    needs libcurl; updates are not checked on PS5.
//
// The real headers are included so the compiler checks every signature.

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <install/update_checker.h>
#include <nfd.h>


// ---------------------------------------------------------------------------
// UpdateChecker
// ---------------------------------------------------------------------------
void UpdateChecker::initialize() {}
bool UpdateChecker::start() { return false; }
UpdateChecker::Result UpdateChecker::check() { return Result::AlreadyUpToDate; }
void UpdateChecker::visitWebsite() {}

// ---------------------------------------------------------------------------
// nativefiledialog-extended
// ---------------------------------------------------------------------------
extern "C" {
static const char *const kNfdError = "File dialogs are not available on PS5.";

nfdresult_t NFD_Init(void) { return NFD_OKAY; }
void NFD_Quit(void) {}
const char *NFD_GetError(void) { return kNfdError; }
void NFD_FreePathU8(nfdu8char_t *) {}
nfdresult_t NFD_OpenDialogMultipleN(const nfdpathset_t **outPaths, const nfdnfilteritem_t *, nfdfiltersize_t, const nfdnchar_t *) {
    *outPaths = nullptr;
    return NFD_CANCEL;
}
nfdresult_t NFD_PickFolderMultipleN(const nfdpathset_t **outPaths, const nfdnchar_t *) {
    *outPaths = nullptr;
    return NFD_CANCEL;
}
nfdresult_t NFD_SaveDialogU8_With_Impl(nfdversion_t, nfdu8char_t **outPath, const nfdsavedialogu8args_t *) {
    *outPath = nullptr;
    return NFD_CANCEL;
}
nfdresult_t NFD_PathSet_GetCount(const nfdpathset_t *, nfdpathsetsize_t *count) {
    *count = 0;
    return NFD_OKAY;
}
nfdresult_t NFD_PathSet_GetPathN(const nfdpathset_t *, nfdpathsetsize_t, nfdnchar_t **outPath) {
    *outPath = nullptr;
    return NFD_ERROR;
}
void NFD_PathSet_FreePathN(const nfdnchar_t *) {}
void NFD_PathSet_Free(const nfdpathset_t *) {}
} // extern "C"
