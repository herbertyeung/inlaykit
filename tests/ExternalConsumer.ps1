param(
    [Parameter(Mandatory)][string]$Source,
    [Parameter(Mandatory)][string]$Build,
    [Parameter(Mandatory)][string]$Dependencies,
    [Parameter(Mandatory)][string]$Scratch
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$Source = (Resolve-Path $Source).Path
$Build = (Resolve-Path $Build).Path
$Dependencies = (Resolve-Path $Dependencies).Path
if (Test-Path $Scratch) {throw 'Use a fresh external directory'}
$root = (New-Item -ItemType Directory -Path $Scratch).FullName.Replace('\','/')
Copy-Item "$PSScriptRoot/consumer" "$root/consumer" -Recurse
Copy-Item "$Dependencies/prefix" "$root/freetype" -Recurse
Copy-Item "$Dependencies/SDL3-3.4.22" "$root/sdl" -Recurse
cmake --install $Build --config Release --prefix "$root/origin" | Out-Null
Move-Item "$root/origin" "$root/moved SDK"
$forbidden = @($Source, $Build, $Dependencies, "$root/origin") |
    ForEach-Object { $_.Replace('\','/') }
function CheckPaths($files) {
    foreach ($file in $files) {
        $text = (Get-Content -Raw -LiteralPath $file.FullName).Replace('\','/')
        foreach ($path in $forbidden) {
            if ($text.IndexOf($path,[StringComparison]::OrdinalIgnoreCase) -ge 0) {
                throw "Non-relocatable reference to $path in $file"
            }
        }
    }
}
CheckPaths (Get-ChildItem "$root/moved SDK" -Recurse -Filter *.cmake)
foreach ($file in 'LICENSE','NOTICE.md') {
    if (!(Test-Path -LiteralPath "$root/moved SDK/share/EditorKit/licenses/$file")) {
        throw "Missing InlayKit notice: $file"
    }
}
foreach ($name in 'Khronos','RmlUi','RmlUiDebuggerFonts','Containers','FreeType','FreeTypeModules','SDL3','Shadercross') {
    if (!(Test-Path -LiteralPath "$root/moved SDK/share/EditorKit/licenses/$name.txt")) {
        throw "Missing Windows SDK license: $name"
    }
}
cmake -S "$root/consumer" -B "$root/mismatch" -G 'Visual Studio 18 2026' -A x64 `
    "-DCMAKE_PREFIX_PATH=$root/moved SDK;$root/freetype" -DCHECK_SDL_MISMATCH=ON
"PASS SDL target mismatch"
foreach ($mode in 'widgets','package','legacy','source') {
    $dir = "$root/$mode"
    $options = @(switch ($mode) {
        'widgets' { '-DWITH_HOST=OFF'; "-DCMAKE_PREFIX_PATH=$root/moved SDK;$root/freetype"; '-DCMAKE_DISABLE_FIND_PACKAGE_SDL3=ON' }
        'package' { '-DQUALIFY_RELEASE=ON'; "-DCMAKE_PREFIX_PATH=$root/moved SDK;$root/freetype;$root/sdl" }
        'legacy' { '-DKIT_PACKAGE=EditorKit'; '-DQUALIFY_RELEASE=ON'; "-DCMAKE_PREFIX_PATH=$root/moved SDK;$root/freetype;$root/sdl" }
        'source' { "-DEDITOR_KIT=$Source"; "-DKIT_DEPS=$Dependencies"; '-DKIT_GL3=OFF' }
    })
    cmake -S "$root/consumer" -B $dir -G 'Visual Studio 18 2026' -A x64 @options
    cmake --build $dir --config Release -j 6
    if ($mode -ne 'source') {CheckPaths (Get-Item "$dir/consumer.vcxproj")}
    if ($mode -eq 'widgets') {
        & "$dir/Release/consumer.exe"
    } else {
        if ($mode -in 'package','legacy') {
            CheckPaths (Get-Item "$dir/installed.vcxproj")
            & "$dir/Release/installed.exe" direct3d12
        }
        & "$dir/Release/consumer.exe" direct3d12
        & "$dir/Release/consumer.exe" vulkan
        if ($mode -eq 'package') {& "$dir/Release/consumer.exe" gl}
    }
    "PASS $mode"
}
