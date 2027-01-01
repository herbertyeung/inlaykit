param([ValidateRange(0,3600)][int]$SoakSeconds=0,[switch]$Platform,[switch]$WindowsUI)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
Push-Location $PSScriptRoot
try {
    $filters=@()
    $drivers=@('direct3d12','vulkan')
    if ($WindowsUI) {
        Write-Warning "Only Vulkan window tests excluded; Vulkan offscreen checks remain enabled."
        $filters=@('-E','^(gallery|showcase|quality_ui)_vulkan$')
        $drivers=@('direct3d12')
    }
    ctest --test-dir build -C Release --output-on-failure --no-tests=error @filters | Tee-Object build/tests.txt
    if ($LASTEXITCODE -ne 0) { throw "CTest failed" }
    $cache=Get-Content build/CMakeCache.txt
    if ($cache -match '^KIT_SHOWCASE:BOOL=(ON|True|1)$') {
        foreach ($driver in $drivers) {
            & ./build/Release/kit_pixels.exe $driver | Tee-Object "build/pixels-$driver.txt"
            & ./build/Release/kit_showcase.exe $driver --bench | Tee-Object "build/bench-$driver.txt"
            & ./build/Release/kit_showcase.exe $driver --gallery-bench | Tee-Object "build/gallery-$driver.txt"
        }
        Push-Location build
        try {
            & ./Release/kit_showcase.exe direct3d12 --review
            & ./Release/kit_showcase.exe direct3d12 --displays | Tee-Object displays.txt
            if ($SoakSeconds) {
                & ./Release/kit_showcase.exe direct3d12 --soak $SoakSeconds | Tee-Object soak.txt
            }
        } finally { Pop-Location }
    }
    if ($Platform -and ($cache -match '^KIT_SHOWCASE:BOOL=(ON|True|1)$')) {
        $probe = Start-Process -FilePath (Resolve-Path build/Release/kit_showcase.exe) `
            -ArgumentList 'direct3d12','--ime' -WorkingDirectory (Resolve-Path build) -WindowStyle Normal `
            -RedirectStandardOutput (Join-Path $PSScriptRoot 'build/ime-window.txt') `
            -RedirectStandardError (Join-Path $PSScriptRoot 'build/ime-error.txt') -Wait -PassThru
        Get-Content build/ime-window.txt,build/ime-error.txt
        if ($probe.ExitCode) { throw "Native IME validation failed" }
    }
} finally { Pop-Location }
