param(
    [switch]$Dxil
)
$ErrorActionPreference = "Stop"

$shaders = @(
    @{ Src = "shaders\room.vert";    Spv = "shaders\room.vert.spv";    Dxil = "shaders\room.vert.dxil" },
    @{ Src = "shaders\room.frag";    Spv = "shaders\room.frag.spv";    Dxil = "shaders\room.frag.dxil" },
    @{ Src = "shaders\skinned.vert"; Spv = "shaders\skinned.vert.spv"; Dxil = "shaders\skinned.vert.dxil" },
    @{ Src = "shaders\video.vert";   Spv = "shaders\video.vert.spv";   Dxil = "shaders\video.vert.dxil" },
    @{ Src = "shaders\video.frag";   Spv = "shaders\video.frag.spv";   Dxil = "shaders\video.frag.dxil" },
    @{ Src = "shaders\ui.vert";       Spv = "shaders\ui.vert.spv";       Dxil = "shaders\ui.vert.dxil" },
    @{ Src = "shaders\ui.frag";       Spv = "shaders\ui.frag.spv";       Dxil = "shaders\ui.frag.dxil" },
    @{ Src = "shaders\particle.vert"; Spv = "shaders\particle.vert.spv"; Dxil = "shaders\particle.vert.dxil" }
)

foreach ($s in $shaders) {
    & glslc $s.Src -o $s.Spv
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    if ($Dxil) {
        & shadercross $s.Spv -o $s.Dxil
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
}

Write-Host "Compiled KlotOR shaders to SPIR-V" $(if ($Dxil) { "and DXIL" } else { "" })
