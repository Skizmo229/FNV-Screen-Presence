# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Screen Presence contributors

<#
.SYNOPSIS
Builds ScreenPresence.dll, the programs that test it, and the small tools that use its code.

.DESCRIPTION
Needs Visual Studio 2022 or newer, or its Build Tools, with the "Desktop development with C++" workload.
Everything is 32-bit, like the game. The results go into the build folder at the top of the repository:

    build\plugin\ScreenPresence.dll     the plugin, from every .cpp below src\
    build\tests\<name>.exe              one for each .cpp in tests\plugin, linked with the plugin's own code
    build\tools\<name>.exe              one for each folder of tools\ that has .cpp files

A test program can have more files, in a folder with its name beside it. What the programs share is in
tests\plugin\shared and tests\plugin\made_up_game.

The test programs lie at a fixed address and take up the memory at which the game has its data, so that the plugin
finds a made-up game there.

.PARAMETER Target
What to build: Plugin, Tests, Tools, or All (the usual one).

.PARAMETER Test
Of the test programs only this one, for example robot_tests.

.EXAMPLE
powershell -ExecutionPolicy Bypass -File plugin\ScreenPresence\build.ps1

.EXAMPLE
powershell -ExecutionPolicy Bypass -File plugin\ScreenPresence\build.ps1 -Target Tests -Test robot_tests
#>
param(
	[ValidateSet('All', 'Plugin', 'Tests', 'Tools')][string]$Target = 'All',
	[string]$Test = ''
)
$ErrorActionPreference = 'Stop'

$plugin = $PSScriptRoot
$source = Join-Path $plugin 'src'
$repository = (Resolve-Path (Join-Path $plugin '..\..')).Path
$tests = Join-Path $repository 'tests\plugin'
$output = Join-Path $repository 'build'
$objects = Join-Path $output 'obj'

$compilerOptions = @(
	'/nologo', '/c', '/MP', '/O2', '/MT', '/EHsc', '/std:c++17', '/W3', '/utf-8'
	'/DWIN32', '/D_WINDOWS', '/DNOMINMAX', '/DWIN32_LEAN_AND_MEAN', '/D_CRT_SECURE_NO_WARNINGS'
)
$libraries = @(
	'mfplat.lib', 'mfreadwrite.lib', 'mfuuid.lib', 'ole32.lib', 'winmm.lib', 'user32.lib', 'd3d9.lib'
)

# Media Foundation is only loaded when it is used: the N editions of Windows don't have it, and neither has a Windows
# Server, on which unit_tests has to run.
$loadMediaFoundationLate = @('/DELAYLOAD:mfplat.dll', '/DELAYLOAD:mfreadwrite.dll', 'delayimp.lib')

# The lines in which the compiler and the linker only say what they are doing.
$progress = '^\S+\.cpp$|^Generating Code|^Compiling|Creating library'

# Takes over the environment of the Visual Studio compiler for 32-bit programs, unless this is one already.
function Use-Compiler
{
	if ($env:VSCMD_ARG_TGT_ARCH -eq 'x86' -and (Get-Command cl.exe -ErrorAction SilentlyContinue)) { return }
	$installer = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
	if (-not (Test-Path $installer)) { throw 'Visual Studio 2022 or its Build Tools are not installed' }
	$compiler = 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64'
	$studio = & $installer -latest -products * -requires $compiler -property installationPath
	if (-not $studio) { throw 'the C++ tools of Visual Studio are not installed' }
	$batch = Join-Path $studio 'VC\Auxiliary\Build\vcvars32.bat'
	foreach ($line in (& cmd.exe /c "`"$batch`" >nul 2>nul && set"))
	{
		$name, $value = $line -split '=', 2
		if ($value) { Set-Item -Path "env:$name" -Value $value }
	}
}

# Compiles files into build\obj\<Folder>, and returns what has come out. No two of the files may have the same name.
function Invoke-Compiler([string]$Folder, [string[]]$Files, [string[]]$MoreOptions = @())
{
	$place = Join-Path $objects $Folder
	New-Item -ItemType Directory -Force $place | Out-Null
	Get-ChildItem $place -Filter '*.obj' | Remove-Item -Force
	& cl.exe @compilerOptions @MoreOptions "/Fo$place\" @Files | Where-Object { $_ -notmatch $progress } | Out-Host
	if ($LASTEXITCODE -ne 0) { throw "compiling $Folder failed" }
	Get-ChildItem $place -Filter '*.obj' | ForEach-Object { $_.FullName }
}

# Links objects into a program or a DLL.
function Invoke-Linker([string]$File, [string[]]$Options, [string[]]$Compiled)
{
	New-Item -ItemType Directory -Force (Split-Path $File) | Out-Null
	& link.exe /nologo /MACHINE:X86 "/OUT:$File" @Options @Compiled @libraries |
		Where-Object { $_ -notmatch $progress } |
		Out-Host
	if ($LASTEXITCODE -ne 0) { throw "linking $File failed" }
	Write-Host "built $File"
}

# Compiles everything of the plugin. The plugin and the tests are linked from the same objects.
function Invoke-PluginCompiler
{
	$files = Get-ChildItem $source -Recurse -Filter '*.cpp' | ForEach-Object { $_.FullName }
	Invoke-Compiler 'plugin' $files
}

function Build-Plugin([string[]]$PluginObjects)
{
	$library = Join-Path $objects 'ScreenPresence.lib'
	$options = @('/DLL', "/DEF:$plugin\exports.def", "/IMPLIB:$library") + $loadMediaFoundationLate
	Invoke-Linker (Join-Path $output 'plugin\ScreenPresence.dll') $options $PluginObjects
}

# The .cpp files of a folder, without those below it.
function Get-Source([string]$Folder)
{
	Get-ChildItem $Folder -Filter '*.cpp' -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName }
}

# Compiles what the test programs share into a library, from which each takes what it uses. One file is in assembler,
# see there.
function Build-TestLibrary
{
	$files = @(Get-Source (Join-Path $tests 'shared')) + @(Get-Source (Join-Path $tests 'made_up_game'))
	$compiled = @(Invoke-Compiler 'test_library' $files "/I$source", "/I$tests")
	$room = Join-Path $objects 'test_library\room_for_game_code.obj'
	& ml.exe /nologo /c /safeseh "/Fo$room" (Join-Path $tests 'made_up_game\room_for_game_code.asm') | Out-Null
	if ($LASTEXITCODE -ne 0) { throw 'assembling room_for_game_code failed' }
	$library = Join-Path $objects 'test_library.lib'
	& lib.exe /nologo "/OUT:$library" @compiled $room | Out-Host
	if ($LASTEXITCODE -ne 0) { throw 'making the library of the tests failed' }
	$library
}

# Each .cpp in tests\plugin is a program, together with those in the folder of its name. It is linked with everything
# of the plugin but its entry point.
function Build-Test([string[]]$PluginObjects)
{
	$programs = Get-ChildItem $tests -Filter '*.cpp'
	if ($Test) { $programs = $programs | Where-Object BaseName -eq $Test }
	if (-not $programs) { throw "there is no test called $Test" }
	$library = Build-TestLibrary
	$tested = $PluginObjects | Where-Object { $_ -notmatch '\\plugin_main\.obj$' }
	foreach ($program in $programs)
	{
		$files = @($program.FullName) + @(Get-Source (Join-Path $tests $program.BaseName))
		$compiled = @(Invoke-Compiler $program.BaseName $files "/I$source", "/I$tests")
		$file = Join-Path $output "tests\$($program.BaseName).exe"
		$options = @('/SUBSYSTEM:CONSOLE', '/DYNAMICBASE:NO') + $loadMediaFoundationLate
		Invoke-Linker $file $options ($compiled + $tested + $library)
	}
}

# Each folder of tools\ that has .cpp files is a program with that name, linked with the plugin like a test.
function Build-Tool([string[]]$PluginObjects)
{
	$ofPlugin = $PluginObjects | Where-Object { $_ -notmatch '\\plugin_main\.obj$' }
	foreach ($folder in Get-ChildItem (Join-Path $repository 'tools') -Directory)
	{
		$files = @(Get-Source $folder.FullName)
		if (-not $files) { continue }
		$compiled = @(Invoke-Compiler $folder.Name $files "/I$source")
		$options = @('/SUBSYSTEM:CONSOLE') + $loadMediaFoundationLate
		Invoke-Linker (Join-Path $output "tools\$($folder.Name).exe") $options ($compiled + $ofPlugin)
	}
}

Use-Compiler
$pluginObjects = Invoke-PluginCompiler
if ($Target -in 'All', 'Plugin') { Build-Plugin $pluginObjects }
if ($Target -in 'All', 'Tests') { Build-Test $pluginObjects }
if ($Target -in 'All', 'Tools') { Build-Tool $pluginObjects }
