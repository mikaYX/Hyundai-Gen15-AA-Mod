param([Parameter(Mandatory)][string]$Sdk,[switch]$Exchange,[switch]$Video,[string]$DisplayDecoder,[string]$ReferenceHaa)

$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$sdkRoot = (Resolve-Path -LiteralPath $Sdk).Path
$mips = Join-Path $sdkRoot 'bin/I386/MIPS'
$hostTools = Join-Path $sdkRoot 'bin/I386'
$headers = Join-Path $sdkRoot 'ce5-standard/Include/MIPSII'
$libraries = Join-Path $sdkRoot 'ce5-standard/Lib/MIPSII'
$compiler = Join-Path $mips 'cl.exe'
$linker = Join-Path $mips 'link.exe'
if (-not (Test-Path -LiteralPath $linker -PathType Leaf)) {
    $linker = Join-Path $hostTools 'link.exe'
}
foreach ($required in $compiler, $linker, (Join-Path $headers 'windows.h'), (Join-Path $libraries 'coredll.lib')) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "SDK MIPS incomplet. Fichier absent $required" }
}

$display = [bool]$DisplayDecoder
if ($display) {
    $Video = $true
    $decoder = (Resolve-Path -LiteralPath $DisplayDecoder).Path
}
if ($ReferenceHaa) {
    if (-not $display) { throw 'Le clip de référence nécessite le kit affichage' }
    $clip = (Resolve-Path -LiteralPath $ReferenceHaa).Path
}
$kitName = if ($display) { 'CarlinkDisplay-Kit' } elseif ($Video) { 'CarlinkVideo-Kit' } elseif ($Exchange) { 'CarlinkExchange-Kit' } else { 'CarlinkPipes-Kit' }
$out = Join-Path $repo "build/$kitName"
$work = Join-Path $out 'obj'
New-Item -ItemType Directory -Force $work | Out-Null
$originalPath = $env:Path
Push-Location $work
try {
    $env:Path = "$mips;$hostTools;$originalPath"
    $defines = '/DUNICODE','/D_UNICODE','/DUNDER_CE=600','/D_WIN32_WCE=0x600','/DMIPS','/D_MIPS_','/DMIPSII','/DM81_WINCE','/DIX35_CARLINK_PIPE_TEST'
    $exchangeDefine = ''
    if ($Exchange -or $Video) {
        $defines += '/DIX35_CARLINK_EXCHANGE'
        $exchangeDefine = '#define IX35_CARLINK_EXCHANGE'
    }
    if ($Video) {
        $defines += '/DIX35_CARLINK_VIDEO'
        $exchangeDefine += [Environment]::NewLine + '#define IX35_CARLINK_VIDEO'
    }
    if ($display) {
        $defines += '/DIX35_CARLINK_DISPLAY'
        $exchangeDefine += [Environment]::NewLine + '#define IX35_CARLINK_DISPLAY'
    }
    if ($ReferenceHaa) {
        $exchangeDefine += [Environment]::NewLine + '#define IX35_CARLINK_REFERENCE'
    }
    & $compiler /nologo /c /W3 /Od /Zl @defines "/I$headers" "/I$PSScriptRoot" /FoCarlinkHost.obj (Join-Path $PSScriptRoot 'HyundaiCapture103.c')
    if ($LASTEXITCODE) { throw 'Échec de compilation du pilote Carlinkit' }

    $exports = 'Init','Deinit','Open','Close','Read','Write','Seek','IOControl','PowerUp','PowerDown' |
        ForEach-Object { "/export:CAP_$_" }
    $linkOptions = '/nologo','/machine:MIPS','/subsystem:windowsce,6.00','/nodefaultlib','/incremental:no','/dll','/entry:DllMain','/out:IX35CarlinkHost.dll'
    & $linker @linkOptions "/libpath:$libraries" CarlinkHost.obj coredll.lib @exports
    if ($LASTEXITCODE) { throw 'Échec de création de la DLL Windows CE' }

    $dll = Join-Path $work 'IX35CarlinkHost.dll'
    $size = (Get-Item -LiteralPath $dll).Length
    $crc = python -c "import pathlib,sys,zlib; print(f'{zlib.crc32(pathlib.Path(sys.argv[1]).read_bytes()):08x}')" $dll
    if ($LASTEXITCODE -or $crc -notmatch '^[0-9a-f]{8}$') { throw 'Empreinte CRC invalide' }
    $launcher = (Join-Path $PSScriptRoot 'ix35_usbware_trace.c').Replace('\','/')
    @"
#define IX35_CARLINK_PIPE_TEST
$exchangeDefine
#define IX35_CARLINK_DLL_SIZE $size
#define IX35_CARLINK_DLL_CRC 0x$($crc)UL
#include "$launcher"
"@ | Set-Content -LiteralPath 'carlink_launcher.c' -Encoding ascii
    python (Join-Path $repo 'radio/player/build_exe.py') 'carlink_launcher.c' 'IX35CarlinkPipes.exe'
    if ($LASTEXITCODE) { throw 'Échec de création du lanceur' }

    $exeSize = (Get-Item -LiteralPath 'IX35CarlinkPipes.exe').Length
    $exeCrc = python -c "import pathlib,sys,zlib; print(f'{zlib.crc32(pathlib.Path(sys.argv[1]).read_bytes()):08x}')" 'IX35CarlinkPipes.exe'
    if ($LASTEXITCODE -or $exeCrc -notmatch '^[0-9a-f]{8}$') { throw 'Empreinte CRC du lanceur invalide' }
    $installer = (Join-Path $repo 'radio/launcher/ix35_carlink_test_installer.c').Replace('\','/')
    $displayManifest = ''
    if ($display) {
        $viewer = 'IX35CarlinkView.exe'
        python (Join-Path $repo 'radio/player/build_exe.py') (Join-Path $repo 'radio/player/src/IX35CarlinkView.c') $viewer
        if ($LASTEXITCODE) { throw 'Échec de compilation du lecteur vidéo' }
        $displayManifest = '#define IX35_CARLINK_DISPLAY'
        $extraFiles = @(@{Name='VIEW';Path=$viewer},@{Name='DEC';Path=$decoder})
        if ($ReferenceHaa) {
            $reference = 'IX35CarlinkReference.exe'
            python (Join-Path $repo 'radio/player/build_exe.py') (Join-Path $repo 'radio/player/src/IX35CarlinkReference.c') $reference
            if ($LASTEXITCODE) { throw 'Échec de compilation du lecteur de référence' }
            $displayManifest += [Environment]::NewLine + '#define IX35_CARLINK_REFERENCE'
            $extraFiles += @(@{Name='REF';Path=$reference},@{Name='HAA';Path=$clip})
        }
        foreach ($item in $extraFiles) {
            $length = (Get-Item -LiteralPath $item.Path).Length
            $fingerprint = python -c "import pathlib,sys,zlib; print(f'{zlib.crc32(pathlib.Path(sys.argv[1]).read_bytes()):08x}')" $item.Path
            if ($LASTEXITCODE -or $fingerprint -notmatch '^[0-9a-f]{8}$') { throw 'Empreinte CRC vidéo invalide' }
            $displayManifest += [Environment]::NewLine + "#define IX35_CARLINK_$($item.Name)_SIZE $length"
            $displayManifest += [Environment]::NewLine + "#define IX35_CARLINK_$($item.Name)_CRC 0x$($fingerprint)UL"
        }
    }
    @"
$displayManifest
#define IX35_CARLINK_DLL_SIZE $size
#define IX35_CARLINK_DLL_CRC 0x$($crc)UL
#define IX35_CARLINK_EXE_SIZE $exeSize
#define IX35_CARLINK_EXE_CRC 0x$($exeCrc)UL
#include "$installer"
"@ | Set-Content -LiteralPath 'carlink_test_installer.c' -Encoding ascii
    python (Join-Path $repo 'radio/player/build_exe.py') 'carlink_test_installer.c' 'Lancer-Test-Carlinkit.exe'
    if ($LASTEXITCODE) { throw "Échec de création de l’exécutable de préparation" }

    Copy-Item -LiteralPath $dll -Destination $out
    Copy-Item -LiteralPath 'IX35CarlinkPipes.exe','Lancer-Test-Carlinkit.exe' -Destination $out
    if ($display) {
        Copy-Item -LiteralPath $decoder -Destination (Join-Path $out 'IX35Dec3.dll')
        Copy-Item -LiteralPath $viewer -Destination $out
    }
    if ($ReferenceHaa) {
        $clipTarget = Join-Path $out 'CarlinkReference.haa'
        if ($clip -ne $clipTarget) { Copy-Item -LiteralPath $clip -Destination $clipTarget }
        Copy-Item -LiteralPath $reference -Destination $out
    }
    Get-FileHash -LiteralPath (Join-Path $out 'IX35CarlinkHost.dll'),(Join-Path $out 'IX35CarlinkPipes.exe'),(Join-Path $out 'Lancer-Test-Carlinkit.exe')
}
finally {
    Pop-Location
    $env:Path = $originalPath
}
