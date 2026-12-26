param([switch]$KitOnly,[switch]$ShowcaseOnly,[switch]$WidgetsOnly)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Push-Location $PSScriptRoot
try {
    New-Item build/downloads -ItemType Directory -Force | Out-Null
    function Source($Name, $Folder, $Url, $Sha) {
        $zip = "build/downloads/$Name.zip"
        if (!(Test-Path $zip)) { curl.exe -fsSL --retry 2 -o $zip $Url }
        if ((Get-FileHash $zip).Hash -ne $Sha) { throw "SHA256 mismatch: $zip" }
        if (!(Test-Path "build/$Folder")) { tar.exe -xf $zip -C build }
    }
    Source rml RmlUi-6.3 https://codeload.github.com/mikke89/RmlUi/zip/refs/tags/6.3 BFB340660E4BCE38D4211CFFC836CFBE1BE676AA36EF9CC48E7DF3855EE74FE3
    Source ft freetype-VER-2-14-1 https://codeload.github.com/freetype/freetype/zip/refs/tags/VER-2-14-1 9CA6E4DF3E5E2CCC4839BA55501E9168DBAD7B32EF3B970CB681FD89479C75A3
    if (!$WidgetsOnly) {
        Source sdl SDL3-3.4.22 https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-devel-3.4.22-VC.zip 8E2ABF2C6A0D91593B1CC9AF6DA5368F916DA7FC8DEFAE1BB1921247BA30954B
    }
    $vs = @('-G','Visual Studio 18 2026','-A','x64')
    cmake -S build/freetype-VER-2-14-1 -B build/ft @vs -DFT_DISABLE_ZLIB=ON -DFT_DISABLE_PNG=ON -DFT_DISABLE_BZIP2=ON -DFT_DISABLE_BROTLI=ON -DFT_DISABLE_HARFBUZZ=ON -DBUILD_SHARED_LIBS=OFF -DCMAKE_INSTALL_PREFIX=build/prefix
    cmake --build build/ft --config Release --target INSTALL -j 6
    $examples = !$KitOnly -and !$WidgetsOnly
    $gpuLab = $examples -and $ShowcaseOnly
    cmake -S . -B build @vs "-DKIT_HOST=$(!$WidgetsOnly)" "-DKIT_SHOWCASE=$gpuLab" "-DKIT_MESH=$gpuLab" "-DKIT_EXAMPLES=$examples"
    cmake --build build --config Release -j 6
} finally { Pop-Location }
