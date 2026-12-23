# ============================================================================
# tools/ci/cortafuegos-notebook.ps1 - la PC de pruebas, sin el aviso del Firewall de Windows
#
# Windows no tiene reglas por carpeta: van por programa. Esto pone una regla de entrada que
# permite cada .exe de la carpeta de pruebas y sus subcarpetas, y apaga (no borra) las de
# bloqueo que dejo el aviso para esos mismos programas, porque le ganan a las de permitir.
# No toca reglas de otros programas y no apaga el firewall. Se puede correr las veces que haga
# falta: solo agrega lo que falta. Lo corre compilar-en-notebook.sh despues de cada compilacion,
# por los programas nuevos.
#
# Las reglas quedan en el grupo "Broadcast Appliance pruebas". Para sacarlas todas:
#   Remove-NetFirewallRule -Group "Broadcast Appliance pruebas"
#
# Uso (como administrador): cortafuegos-notebook.ps1 [-Ver]      -Ver: cuenta y no cambia nada
# Sin acentos a proposito: PowerShell 5.1 lee un .ps1 sin BOM en la pagina de codigos de la PC.
# ============================================================================
param([switch]$Ver)
$ErrorActionPreference = 'Stop'
$carpeta = 'D:\ba-prueba-rendimiento\'
$grupo = 'Broadcast Appliance pruebas'

$fw = New-Object -ComObject HNetCfg.FwPolicy2
$permitidos = @{}
$bloqueos = @()
foreach ($r in $fw.Rules) {
    if (-not $r.ApplicationName) { continue }
    $exe = [Environment]::ExpandEnvironmentVariables($r.ApplicationName)
    if (-not $exe.StartsWith($carpeta, [StringComparison]::OrdinalIgnoreCase)) { continue }
    if (-not $r.Enabled) { continue }
    if ($r.Action -eq 0) { $bloqueos += $r }
    elseif ($r.Grouping -eq $grupo) { $permitidos[$exe.ToLowerInvariant()] = $true }
}

foreach ($r in $bloqueos) {
    Write-Output ("bloqueo: {0} ({1})" -f $r.ApplicationName, $r.Name)
    if (-not $Ver) { $r.Enabled = $false }
}

$programas = @(Get-ChildItem -LiteralPath $carpeta -Recurse -File -Filter *.exe | Where-Object { $_.Extension -eq '.exe' })
$nuevas = 0
foreach ($p in $programas) {
    if ($permitidos.ContainsKey($p.FullName.ToLowerInvariant())) { continue }
    $nuevas++
    if ($Ver) { continue }
    $r = New-Object -ComObject HNetCfg.FWRule
    $r.Name = 'BA pruebas: ' + $p.FullName.Substring($carpeta.Length)
    $r.Description = 'Programa de pruebas de Broadcast Appliance (tools/ci/cortafuegos-notebook.ps1)'
    $r.Grouping = $grupo
    $r.ApplicationName = $p.FullName
    $r.Direction = 1          # entrada
    $r.Action = 1             # permitir
    $r.Protocol = 256         # cualquiera
    $r.Profiles = 0x7fffffff  # todos: el aviso sale en el perfil de la red que haya
    $r.Enabled = $true
    $fw.Rules.Add($r)
}

$que = if ($Ver) { 'faltan' } else { 'agregadas' }
Write-Output ("[cortafuegos] programas: {0}; reglas {1}: {2}; bloqueos {3}: {4}" -f `
    $programas.Count, $que, $nuevas, $(if ($Ver) { 'vigentes' } else { 'apagados' }), $bloqueos.Count)
foreach ($perfil in @(@('dominio', 1), @('privado', 2), @('publico', 4))) {
    Write-Output ("[cortafuegos] firewall {0}: {1}" -f $perfil[0], $(if ($fw.FirewallEnabled($perfil[1])) { 'encendido' } else { 'APAGADO' }))
}
