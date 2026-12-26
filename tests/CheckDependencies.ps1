param([Parameter(Mandatory)][string]$Build)
$ErrorActionPreference = 'Stop'
$buildRoot = (Resolve-Path $Build).Path
foreach ($name in 'editor_kit','kit_host','kit_backend','kit_gallery','kit_catalog_demo','kit_showcase') {
    $logs = Get-ChildItem "$buildRoot/$name.dir/Release" -Recurse -File -Filter '*.read.*.tlog' |
        Where-Object Name -Match '^(CL|link|Lib-link)\.'
    if (!($logs.Name -match '^CL\.') -or !($logs.Name -match '^(link|Lib-link)\.')) {
        throw "Missing compiler or link input evidence for $name"
    }
    $forbidden = '[\\/]examples[\\/](?!catalog[\\/]|showcase[\\/])[^\\/]+[\\/]|[\\/]\w+core\.dll'
    if ($name -eq 'editor_kit') {
        $forbidden += '|[\\/]SDL3[\\/.-]|[\\/]backends[\\/]|[\\/]kit[\\/](Router|Host|ItemView|Menu)\.hpp'
    }
    if ($name -ne 'kit_showcase') {
        $forbidden += '|[\\/]kit_mesh\.lib|[\\/]graphics[\\/]Mesh\.hpp'
    }
    $bad = Select-String -LiteralPath $logs.FullName -Encoding Unicode -Pattern $forbidden
    if ($bad) {throw "Unexpected input for $name : $($bad[0].Line)"}
    "PASS $name ($($logs.Count) MSVC read logs)"
}
