#requires -Version 7.4
# Run after a Release build with KIT_EXAMPLES, KIT_SHOWCASE and KIT_INSTALL.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Dependencies,
      [Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$root = (Resolve-Path "$PSScriptRoot/..").Path
$deps = (Resolve-Path $Dependencies).Path
if (Test-Path -LiteralPath $Destination) {throw 'Choose a fresh destination'}
$out = (New-Item -ItemType Directory -Path $Destination).FullName
$name = 'InlayKit-0.1.2-win64-Release'
$sdk = "$out/$name"
cmake --install "$root/build" --config Release --prefix $sdk | Out-Null
$bin = "$sdk/bin"
New-Item -ItemType Directory -Path $bin,"$sdk/samples","$sdk/samples/examples","$sdk/lib/x64" | Out-Null
function IncludeTree($from,$to) {
    Get-ChildItem -LiteralPath $from | Copy-Item -Destination $to -Recurse
}
IncludeTree "$deps/prefix/include" "$sdk/include"
IncludeTree "$deps/prefix/lib/cmake" "$sdk/lib/cmake"
Copy-Item "$deps/prefix/lib/freetype.lib" "$sdk/lib"
$sdl = "$deps/SDL3-3.4.22"
IncludeTree "$sdl/include" "$sdk/include"
Copy-Item "$sdl/cmake" $sdk -Recurse
Copy-Item "$sdl/lib/x64/SDL3.dll","$sdl/lib/x64/SDL3.lib","$sdl/lib/x64/SDL3_test.lib" "$sdk/lib/x64"
Copy-Item "$root/build/Release/kit_gallery.exe","$root/build/Release/kit_showcase.exe",
    "$root/build/Release/kit_catalog_demo.exe","$root/build/Release/SDL3.dll",
    "$root/build/Release/notices" $bin -Recurse
foreach ($file in 'Tokens.rcss','Widgets.rcss','Workspace.rcss','Showcase.rcss','Gallery.rcss',
                  'Studio.rcss','Showcase.rml','Catalog.rml','Catalog.rcss') {
    Copy-Item -LiteralPath "$root/build/Release/$file" -Destination $bin
}
# The runtime copy of Custom.rcss may contain a local theme.
Copy-Item "$root/examples/showcase/Custom.rcss" $bin
foreach ($shader in 'mesh.vs','mesh.ps','skin.vs','skin.ps') {
    Copy-Item "$root/build/Release/$shader.dxil","$root/build/Release/$shader.spv" $bin
}
Copy-Item "$root/examples/showcase/Forms.hpp","$root/examples/showcase/LaneDemo.hpp" "$sdk/samples/examples"
Copy-Item "$root/tests/consumer" "$sdk/samples" -Recurse
Copy-Item "$root/LICENSE","$root/NOTICE.md","$root/docs/ui-components.md" $sdk
foreach ($file in Get-ChildItem $sdk -Filter '*.cmake' -Recurse) {
    $text = (Get-Content $file.FullName -Raw).Replace('\','/')
    foreach ($path in $root,$deps) {
        if ($text.Contains($path.Replace('\','/'),[StringComparison]::OrdinalIgnoreCase)) {
            throw "Nonportable reference in $file"
        }
    }
}
foreach ($style in 'Tokens.rcss','Widgets.rcss','Workspace.rcss') {
    $folder = if ($style -eq 'Workspace.rcss') {'EditorKitWorkspace'} else {'EditorKit'}
    if ((Get-FileHash "$bin/$style").Hash -ne (Get-FileHash "$sdk/share/$folder/$style").Hash) {
        throw "Mismatched style: $style"
    }
}
$hashes = Get-ChildItem -File -Recurse $sdk | Sort-Object FullName | ForEach-Object {
    $rel = [IO.Path]::GetRelativePath($sdk, $_.FullName).Replace('\','/')
    (Get-FileHash $_.FullName).Hash.ToLowerInvariant() + '  ' + $rel
}
$hashes | Set-Content -Encoding ascii "$sdk/SHA256SUMS"
Push-Location $out
try {
    cmake -E tar cf "$name.zip" --format=zip $name
    "$($hashes.Count) files + SHA256SUMS"
    (Get-FileHash "$name.zip").Hash
} finally {Pop-Location}
