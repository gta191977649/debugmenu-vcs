param([string]$SDK = 'build\loader', [switch]$Test)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path $PSScriptRoot)
try {
    New-Item -ItemType Directory -Force build,dist | Out-Null
    if (!(Test-Path "$SDK\include\vcsplugin.h")) {
        git clone --depth 1 --branch v0.5.16 https://github.com/0xcds4r/gtavcs20-plugin-loader.git $SDK
        if ($LASTEXITCODE) { throw 'Cannot get Plugin Loader SDK' }
    }
    if ((git -C $SDK rev-parse HEAD) -ne 'e1582f4c0b139321e7b45b3b31515e0624762c81') { throw 'Expected Plugin Loader v0.5.16' }
    windres -I src src/resources.rc -O coff -o build/font.o
    if ($LASTEXITCODE) { throw 'Cannot embed font' }
    $common = @('-std=c++17','-DVCS20','-DNOMINMAX','-O2','-fwrapv','-Wall','-Wextra',
                '-Wno-cast-function-type','-static','-isystem',"$SDK/include",
                'src/menu.cpp','src/exports.cpp','vcs20/game.cpp','build/font.o')
    g++ @common -shared -s vcs20/overlay.cpp -o dist/debugmenu.dll -luser32 -lcomctl32 -lpsapi -limm32
    if ($LASTEXITCODE) { throw 'Build failed' }
    Copy-Item "$SDK/LICENSE" dist/LICENSE-PluginLoader.txt
    Copy-Item LICENSE,debugmenu_public.h,vcs20/README.md dist/
    if ($Test) {
        g++ -std=c++17 -O2 -static vcs20/test.cpp -o build/test.exe
        if ($LASTEXITCODE) { throw 'Cannot build API tests' }
        Copy-Item dist/debugmenu.dll build/debugmenu.dll -Force
        & ./build/test.exe
        if ($LASTEXITCODE) { throw 'API tests failed' }
        g++ @common vcs20/render_test.cpp -o build/render_test.exe -luser32 -lcomctl32 -lpsapi -limm32 -ld3d9
        if ($LASTEXITCODE) { throw 'Cannot build render tests' }
        & ./build/render_test.exe
        if ($LASTEXITCODE) { throw 'Render tests failed' }
    }
} finally { Pop-Location }
