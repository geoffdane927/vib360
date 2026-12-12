param(
    [Parameter(Mandatory=$true)][string]$VertexInput,
    [Parameter(Mandatory=$true)][string]$PixelInput,
    [Parameter(Mandatory=$true)][string]$Output
)

function Convert-BinaryToWords([string]$Path) {
    [byte[]]$bytes = [System.IO.File]::ReadAllBytes($Path)
    if (($bytes.Length % 4) -ne 0) {
        throw "Shader bytecode length must be divisible by four: $Path"
    }
    $words = New-Object System.Collections.Generic.List[string]
    for ($i = 0; $i -lt $bytes.Length; $i += 4) {
        $word = [System.BitConverter]::ToUInt32($bytes, $i)
        $words.Add(("0x{0:X8}u" -f $word))
    }
    return $words
}

$vs = Convert-BinaryToWords $VertexInput
$ps = Convert-BinaryToWords $PixelInput
$lines = New-Object System.Collections.Generic.List[string]
$lines.Add("#pragma once")
$lines.Add("static const DWORD g_vibVertexShader[] = {")
for ($i = 0; $i -lt $vs.Count; $i += 8) {
    $last = [Math]::Min($i + 7, $vs.Count - 1)
    $lines.Add("    " + (($vs.GetRange($i, $last - $i + 1)) -join ", ") + ",")
}
$lines.Add("};")
$lines.Add("static const DWORD g_vibPixelShader[] = {")
for ($i = 0; $i -lt $ps.Count; $i += 8) {
    $last = [Math]::Min($i + 7, $ps.Count - 1)
    $lines.Add("    " + (($ps.GetRange($i, $last - $i + 1)) -join ", ") + ",")
}
$lines.Add("};")
[System.IO.File]::WriteAllText($Output, ($lines -join [Environment]::NewLine), [System.Text.Encoding]::ASCII)
