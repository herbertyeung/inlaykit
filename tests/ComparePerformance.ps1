param(
    [Parameter(Mandatory)][string]$Baseline,
    [Parameter(Mandatory)][string]$Candidate,
    [Parameter(Mandatory)][string]$Output,
    [ValidateRange(3,15)][int]$Rounds=3,
    [ValidateSet('direct3d12','vulkan')][string[]]$Drivers=@('direct3d12','vulkan'),
    [switch]$TreeOnly
)
$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $true
$programs = @{baseline=(Resolve-Path $Baseline).Path; candidate=(Resolve-Path $Candidate).Path}
if ($programs.baseline -eq $programs.candidate) {throw 'Provide distinct builds'}
$modes = if ($TreeOnly) {'--bench'} else {'--gallery-bench','--bench'}
$rows = foreach ($driver in $Drivers) {
    for ($n=1; $n -le $Rounds; $n++) {
        $order = @('baseline','candidate')
        if ($n % 2 -eq 0) {[array]::Reverse($order)}
        foreach ($name in $order) {
            foreach ($mode in $modes) {
                $lines = & $programs[$name] $driver $mode
                if ($LASTEXITCODE) {throw "$name $driver $mode failed"}
                $count = 0
                foreach ($line in $lines) {
                    if ($line -match '^(scroll|filter|menu),([^,]+),([^,]+),([^,]+),(\d+),(\d+),(\d+)$') {
                        $scene,$p50,$p95,$p99,$labels,$begin,$end = $Matches[1..7]
                    } elseif ($line -match '^rows=(\d+) .* interrupted=0 p50=(\S+) p95=(\S+) p99=(\S+) .* private_start=(\d+) .* private_end=(\d+)$') {
                        $scene = "tree-$($Matches[1])"
                        $p50,$p95,$p99,$begin,$end = $Matches[2..6]
                        $labels = ''
                    } else {continue}
                    $count++
                    [pscustomobject]@{driver=$driver;round=$n;build=$name;scene=$scene;p50=$p50;p95=$p95;p99=$p99;
                        labels=$labels;private_start=$begin;private_end=$end}
                }
                if ($count -ne 3) {throw "Incomplete or interrupted run: $lines"}
            }
        }
    }
}
$rows | Export-Csv $Output -NoTypeInformation -Encoding utf8
