// The one place StormDock's version is set: Settings, the file's own details and the updater all read it.
#define VER_A 1
#define VER_B 1
#define VER_C 0
// The public half of the key releases are signed with (tools\release.ps1 -NewKey fills it in). Empty = releases aren't signed.
#define UPDATE_KEY "N6so/ohWO/jlWnAt+QmCHwJHev3IC2H1inKPwTD/BNPVI/jhpkoaDKaqRWYQJmnNcdiuTquQEgXCT2PuJqSt7Q=="

#define VER_STR2(x) #x
#define VER_STR(x) VER_STR2(x)
#define VERSION_TEXT VER_STR(VER_A) "." VER_STR(VER_B) "." VER_STR(VER_C)
