<#
.SYNOPSIS
    一键编译并按 ST-Link 序列号自动烧录 NODE / GATEWAY / ACTUATOR 固件（支持三 ST-Link 同时插在 USB 上）。
.EXAMPLE
    .\flash.ps1 node
    .\flash.ps1 gateway
    .\flash.ps1 actuator
    .\flash.ps1 all
    .\flash.ps1 node -NoBuild
    .\flash.ps1 all -BuildOnly
    .\flash.ps1 -SyncEide
#>
[CmdletBinding()]
param(
    [Parameter(Position = 0)]
    [ValidateSet('node', 'gateway', 'actuator', 'all')]
    [string]$Target = 'all',

    [switch]$BuildOnly,
    [switch]$NoBuild,
    [switch]$SkipBoardCheck,
    [switch]$Clean,
    [switch]$SyncEide
)

$ErrorActionPreference = 'Stop'
$ProjectRoot = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectName = 'IntelligentFarm'
$DeviceName = 'STM32F103C8'
$PackDir = '.pack/Keil/STM32F1xx_DFP.2.2.0'
$OutDirRoot = 'build'
$SrcDirs = @('third_party', 'bsp', 'drivers', 'services', 'apps')
$EideUid = '113430a8c000083ac72f7325ae701a99'
$CommonDefines = @('STM32F10X_MD')

$MemoryLayout = [ordered]@{
    RomStart = 0x08000000
    RomSize  = 0x00010000
    RamStart = 0x20000000
    RamSize  = 0x00005000
}

$Ac5CompilerOptions = [ordered]@{
    CXX_FLAGS                      = '--no-multibyte-chars'
    C_FLAGS                        = '--no-multibyte-chars'
    'c99-mode'                     = $true
    'gnu-extensions'               = $true
    'one-elf-section-per-function' = $true
    optimization                   = 'level-0'
    warnings                       = 'all-warnings'
}

$Ac5GlobalOptions = [ordered]@{
    'output-debug-info' = 'enable'
    'use-microLIB'      = $true
}

$Ac5LinkerOptions = [ordered]@{
    '$outputTaskExcludes' = @('.bin')
    'output-format'       = 'elf'
    'ro-base'             = ('0x{0:X8}' -f $MemoryLayout.RomStart)
    'rw-base'             = ('0x{0:X8}' -f $MemoryLayout.RamStart)
}

$CommonIncDirs = @(
    '.',
    '.cmsis/include',
    'RTE/_default',
    'third_party/cmsis',
    'third_party/stm32f10x_stdperiph/inc',
    'bsp/adc',
    'bsp/delay',
    'bsp/hi2c',
    'bsp/iwdg',
    'bsp/si2c',
    'bsp/sys',
    'bsp/uart',
    'drivers/hmi/buzzer',
    'drivers/hmi/key',
    'drivers/hmi/led',
    'drivers/hmi/oled',
    'drivers/comm/lora',
    'services/protocol',
    'services/transport',
    'services/ui',
    'services/system'
)

$CommonExcludes = @(
    'drivers/actuators',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_bkp.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_can.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_cec.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_crc.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_dac.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_dbgmcu.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_exti.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_fsmc.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_rtc.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_sdio.c',
    'third_party/stm32f10x_stdperiph/src/stm32f10x_wwdg.c'
)

$TargetMap = [ordered]@{
    node = [ordered]@{
        Macro       = 'DEVICE_NODE'
        Cfg         = '.eide/stlink-node.cfg'
        ProbeLabel  = 'ST-Link V2J29S7 (SN: 12002200130000315748534E)'
        ExpectedCpu = 'Cortex-M3 r2p0'
        IncDirs     = @(
            'apps/node/inc',
            'drivers/sensors/bh1750',
            'drivers/sensors/jw01',
            'drivers/sensors/ph4052',
            'drivers/sensors/sh393',
            'drivers/sensors/sht30'
        )
        Excludes    = @(
            'apps/actuator',
            'apps/gateway',
            'bsp/spi',
            'drivers/comm/nbiot',
            'drivers/hmi/encoder',
            'drivers/storage',
            'services/automation',
            'services/storage',
            'services/transport/nbiot_transmission.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_spi.c'
        )
    }
    gateway = [ordered]@{
        Macro       = 'DEVICE_GATEWAY'
        Cfg         = '.eide/stlink-gateway.cfg'
        ProbeLabel  = 'ST-Link V2J37S7 (SN: 37FF71064E573436E6BE1943)'
        ExpectedCpu = 'Cortex-M3 r1p1'
        IncDirs     = @(
            'apps/gateway/inc',
            'bsp/spi',
            'drivers/comm/nbiot',
            'drivers/storage/w25q64',
            'services/automation',
            'services/storage'
        )
        Excludes    = @(
            'apps/actuator',
            'apps/node',
            'drivers/hmi/encoder',
            'drivers/sensors',
            'bsp/adc',
            'bsp/hi2c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_adc.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_dma.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_i2c.c'
        )
    }
    actuator = [ordered]@{
        Macro       = 'DEVICE_ACTUATOR'
        Cfg         = '.eide/stlink-actuator.cfg'
        ProbeLabel  = 'ST-Link V2J29S7 (SN: 330042000600004C5251574E)'
        ExpectedCpu = 'Cortex-M3 r2p1'
        IncDirs     = @(
            'apps/actuator/inc',
            'drivers/hmi/encoder'
        )
        Excludes    = @(
            'apps/node',
            'apps/gateway',
            'bsp/adc',
            'bsp/hi2c',
            'bsp/spi',
            'drivers/sensors',
            'drivers/comm/nbiot',
            'drivers/storage',
            'services/automation',
            'services/storage',
            'services/transport/nbiot_transmission.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_adc.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_dma.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_i2c.c',
            'third_party/stm32f10x_stdperiph/src/stm32f10x_spi.c'
        )
    }
}

function Find-ToolPath {
    param(
        [string[]]$Patterns,
        [string]$Label
    )
    foreach ($pat in $Patterns) {
        $hit = Get-ChildItem -Path $pat -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | Select-Object -First 1
        if ($hit) { return $hit.FullName }
    }
    throw "未找到 $Label，请检查 EIDE / Keil 工具链路径。"
}

function Find-ArmccLocation {
    $candidates = @()
    $settingsPath = Join-Path $env:APPDATA 'Code\User\settings.json'
    if (Test-Path $settingsPath) {
        try {
            $raw = Get-Content -Raw -Encoding UTF8 $settingsPath
            if ($raw -match '"EIDE\.ARM\.ARMCC5\.InstallDirectory"\s*:\s*"([^"]+)"') {
                $candidates += $Matches[1].Replace('\\', '\')
            }
        } catch {}
    }
    $candidates += @(
        'F:\Software\Keil_v5\C51_STM32\ARM\ARMCC',
        'C:\Keil_v5\ARM\ARMCC',
        'D:\Keil_v5\ARM\ARMCC'
    )
    foreach ($dir in $candidates) {
        if ($dir -and (Test-Path (Join-Path $dir 'bin\armcc.exe'))) {
            return $dir
        }
    }
    throw '未找到 Keil ARMCC (AC5) 安装目录，请在 EIDE 设置中配置 EIDE.ARM.ARMCC5.InstallDirectory。'
}

function Copy-OrderedMap {
    param(
        [System.Collections.IDictionary]$Source
    )
    $copy = [ordered]@{}
    foreach ($key in $Source.Keys) {
        $val = $Source[$key]
        if ($val -is [System.Collections.IDictionary]) {
            $copy[$key] = Copy-OrderedMap -Source $val
        } elseif ($val -is [System.Collections.IList]) {
            $listCopy = New-Object System.Collections.Generic.List[object]
            foreach ($item in $val) {
                if ($item -is [System.Collections.IDictionary]) {
                    $listCopy.Add((Copy-OrderedMap -Source $item))
                } elseif ($item -is [System.Collections.IList]) {
                    $nested = Copy-OrderedMap -Source ([ordered]@{ v = $item })
                    $listCopy.Add($nested['v'])
                } else {
                    $listCopy.Add($item)
                }
            }
            $copy[$key] = $listCopy.ToArray()
        } else {
            $copy[$key] = $val
        }
    }
    return $copy
}

function Format-YamlScalar {
    param(
        $Value
    )
    if ($null -eq $Value) {
        return 'null'
    }
    if ($Value -is [bool]) {
        if ($Value) { return 'true' } else { return 'false' }
    }
    if ($Value -is [int] -or $Value -is [long] -or $Value -is [double] -or $Value -is [float] -or $Value -is [decimal]) {
        return "$Value"
    }

    $str = [string]$Value
    if ($str.Length -eq 0) {
        return '""'
    }

    $needsQuote = (
        ($str -match '^(?i)(true|false|yes|no|on|off|null|~)$') -or
        ($str -match '^(?i)[-+]?(\.inf|\.nan)$') -or
        ($str -match '^[-+]?(0x[0-9a-fA-F]+|0o[0-7]+|0b[01]+|([0-9]+(\.[0-9]*)?|\.[0-9]+)([eE][-+]?[0-9]+)?)$') -or
        ($str -match '^[\s:#,&*!|>''"%@`?\[\]{}]') -or
        ($str -match '^-(\s|$)') -or
        ($str -match '[\s:]$') -or
        ($str -match ':\s') -or
        ($str -match '\s#') -or
        ($str -match '[\x00-\x1F\x7F]')
    )
    if ($needsQuote) {
        $escaped = $str.Replace('\', '\\').Replace('"', '\"').Replace("`r", '\r').Replace("`n", '\n').Replace("`t", '\t')
        return "`"$escaped`""
    }
    return $str
}

function Add-YamlLines {
    param(
        $Node,
        [int]$Indent,
        [System.Collections.Generic.List[string]]$Lines
    )
    $pad = ' ' * $Indent
    if ($Node -is [System.Collections.IDictionary]) {
        foreach ($key in $Node.Keys) {
            $fmtKey = Format-YamlScalar $key
            $val = $Node[$key]
            if ($val -is [System.Collections.IDictionary]) {
                if ($val.Count -eq 0) {
                    $Lines.Add("$pad${fmtKey}: {}")
                } else {
                    $Lines.Add("$pad${fmtKey}:")
                    Add-YamlLines -Node $val -Indent ($Indent + 2) -Lines $Lines
                }
            } elseif ($val -is [System.Collections.IList]) {
                if ($val.Count -eq 0) {
                    $Lines.Add("$pad${fmtKey}: []")
                } else {
                    $Lines.Add("$pad${fmtKey}:")
                    Add-YamlLines -Node $val -Indent ($Indent + 2) -Lines $Lines
                }
            } else {
                $Lines.Add("$pad${fmtKey}: $(Format-YamlScalar $val)")
            }
        }
    } elseif ($Node -is [System.Collections.IList]) {
        foreach ($item in $Node) {
            if ($item -is [System.Collections.IDictionary]) {
                if ($item.Count -eq 0) {
                    $Lines.Add("$pad- {}")
                } else {
                    $isFirst = $true
                    foreach ($k in $item.Keys) {
                        $fmtK = Format-YamlScalar $k
                        $v = $item[$k]
                        $prefix = if ($isFirst) { "$pad- " } else { "$pad  " }
                        $isFirst = $false
                        if ($v -is [System.Collections.IDictionary]) {
                            if ($v.Count -eq 0) {
                                $Lines.Add("$prefix${fmtK}: {}")
                            } else {
                                $Lines.Add("$prefix${fmtK}:")
                                Add-YamlLines -Node $v -Indent ($Indent + 4) -Lines $Lines
                            }
                        } elseif ($v -is [System.Collections.IList]) {
                            if ($v.Count -eq 0) {
                                $Lines.Add("$prefix${fmtK}: []")
                            } else {
                                $Lines.Add("$prefix${fmtK}:")
                                Add-YamlLines -Node $v -Indent ($Indent + 4) -Lines $Lines
                            }
                        } else {
                            $Lines.Add("$prefix${fmtK}: $(Format-YamlScalar $v)")
                        }
                    }
                }
            } elseif ($item -is [System.Collections.IList]) {
                if ($item.Count -eq 0) {
                    $Lines.Add("$pad- []")
                } else {
                    $Lines.Add("$pad-")
                    Add-YamlLines -Node $item -Indent ($Indent + 2) -Lines $Lines
                }
            } else {
                $Lines.Add("$pad- $(Format-YamlScalar $item)")
            }
        }
    }
}

function New-EideStorageLayout {
    $ramStartHex = '0x{0:x}' -f $MemoryLayout.RamStart
    $ramSizeHex = '0x{0:x}' -f $MemoryLayout.RamSize
    $romStartHex = '0x{0:x}' -f $MemoryLayout.RomStart
    $romSizeHex = '0x{0:x}' -f $MemoryLayout.RomSize

    return [ordered]@{
        RAM = @(
            [ordered]@{ id = 1; isChecked = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; noInit = $false; tag = 'RAM' },
            [ordered]@{ id = 2; isChecked = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; noInit = $false; tag = 'RAM' },
            [ordered]@{ id = 3; isChecked = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; noInit = $false; tag = 'RAM' },
            [ordered]@{ id = 1; isChecked = $true;  mem = [ordered]@{ size = $ramSizeHex; startAddr = $ramStartHex }; noInit = $false; tag = 'IRAM' },
            [ordered]@{ id = 2; isChecked = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; noInit = $false; tag = 'IRAM' }
        )
        ROM = @(
            [ordered]@{ id = 1; isChecked = $false; isStartup = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; tag = 'ROM' },
            [ordered]@{ id = 2; isChecked = $false; isStartup = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; tag = 'ROM' },
            [ordered]@{ id = 3; isChecked = $false; isStartup = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; tag = 'ROM' },
            [ordered]@{ id = 1; isChecked = $true;  isStartup = $true;  mem = [ordered]@{ size = $romSizeHex; startAddr = $romStartHex }; tag = 'IROM' },
            [ordered]@{ id = 2; isChecked = $false; isStartup = $false; mem = [ordered]@{ size = '0x0'; startAddr = '0x0' }; tag = 'IROM' }
        )
    }
}

function Sync-EideConfig {
    $eideDir = Join-Path $ProjectRoot '.eide'
    if (-not (Test-Path $eideDir)) {
        New-Item -ItemType Directory -Force -Path $eideDir | Out-Null
    }

    $baseAddrHex = '0x{0:X8}' -f $MemoryLayout.RomStart
    $targets = [ordered]@{}
    $sortedTargetNames = [string[]]@($TargetMap.Keys)
    [System.Array]::Sort($sortedTargetNames, [System.StringComparer]::Ordinal)
    foreach ($tName in $sortedTargetNames) {
        $info = $TargetMap[$tName]
        $excludes = @(($CommonExcludes + $info.Excludes) | ForEach-Object { $_.TrimEnd('/') })
        $openOcdInterface = '${workspaceFolder}/' + ($info.Cfg -replace '\.cfg$', '')

        $targets[$tName] = [ordered]@{
            cppPreprocessAttrs = [ordered]@{
                defineList = @($CommonDefines + $info.Macro)
                incList    = @($CommonIncDirs + $info.IncDirs)
                libList    = @()
            }
            excludeList        = $excludes
            settings           = [ordered]@{
                debugger = 'cortex-debug'
            }
            toolchain          = 'AC5'
            toolchainConfigMap = [ordered]@{
                AC5 = [ordered]@{
                    archExtensions        = ''
                    cpuType               = 'Cortex-M3'
                    floatingPointHardware = 'none'
                    options               = [ordered]@{
                        version          = 4
                        afterBuildTasks  = @()
                        'asm-compiler'   = [ordered]@{}
                        beforeBuildTasks = @()
                        'c/cpp-compiler' = Copy-OrderedMap -Source $Ac5CompilerOptions
                        global           = Copy-OrderedMap -Source $Ac5GlobalOptions
                        linker           = Copy-OrderedMap -Source $Ac5LinkerOptions
                    }
                    scatterFilePath       = ''
                    storageLayout         = New-EideStorageLayout
                    useCustomScatterFile  = $false
                }
            }
            uploadConfigMap    = [ordered]@{
                JLink   = [ordered]@{
                    baseAddr  = ''
                    bin       = ''
                    cpuInfo   = [ordered]@{
                        cpuName = 'null'
                        vendor  = 'null'
                    }
                    otherCmds = ''
                    proType   = 1
                    speed     = 8000
                }
                OpenOCD = [ordered]@{
                    baseAddr  = $baseAddrHex
                    bin       = ''
                    interface = $openOcdInterface
                    target    = 'stm32f1x'
                }
                STLink  = [ordered]@{
                    address         = $baseAddrHex
                    bin             = ''
                    elFile          = 'None'
                    optionBytes     = ".eide/$tName.st.option.bytes.ini"
                    otherCmds       = ''
                    proType         = 'SWD'
                    resetMode       = 'default'
                    runAfterProgram = $true
                    speed           = 4000
                }
            }
            uploader           = 'OpenOCD'
        }
    }

    $eideDoc = [ordered]@{
        version        = '4.1'
        name           = $ProjectName
        type           = 'ARM'
        deviceName     = $DeviceName
        packDir        = $PackDir
        srcDirs        = @($SrcDirs)
        virtualFolder  = [ordered]@{
            name    = '<virtual_root>'
            files   = @()
            folders = @()
        }
        dependenceList = @()
        outDir         = $OutDirRoot
        miscInfo       = [ordered]@{
            uid = $EideUid
        }
        targets        = $targets
    }

    $lines = New-Object System.Collections.Generic.List[string]
    Add-YamlLines -Node $eideDoc -Indent 0 -Lines $lines
    $yamlText = ($lines -join "`n") + "`n"

    $eidePath = Join-Path $eideDir 'eide.yml'
    [System.IO.File]::WriteAllText($eidePath, $yamlText, (New-Object System.Text.UTF8Encoding($false)))
    Write-Host "[SyncEide] 已从 flash.ps1 同步生成: $eidePath" -ForegroundColor Cyan
}

function New-DefaultBuilderParams {
    param(
        [string]$Name,
        [string]$EideExtDir
    )

    $armccDir = Find-ArmccLocation
    $msysDir = Join-Path $env:USERPROFILE '.eide\bin\builder\msys\bin'
    $py3Cmd = Join-Path $env:USERPROFILE '.eide\bin\python36\python3.exe'

    $globalOpts = Copy-OrderedMap -Source $Ac5GlobalOptions
    $globalOpts['microcontroller-cpu'] = 'cortex-m3'
    $globalOpts['microcontroller-fpu'] = 'cortex-m3'
    $globalOpts['microcontroller-float'] = 'cortex-m3'
    $globalOpts['$arch-extensions'] = ''
    $globalOpts['$clang-arch-extensions'] = ''
    $globalOpts['$armlink-arch-extensions'] = ''

    $linkerOpts = Copy-OrderedMap -Source $Ac5LinkerOptions
    $linkerOpts['link-scatter'] = @()

    return [ordered]@{
        name                 = $ProjectName
        target               = $Name
        toolchain            = 'AC5'
        toolchainLocation    = $armccDir
        toolchainCfgFile     = if ($EideExtDir) { Join-Path $EideExtDir 'res\data\models\arm.v5.model.json' } else { '' }
        buildMode            = 'fast|multhread'
        showRepathOnLog      = $true
        threadNum            = 8
        rootDir              = $ProjectRoot
        dumpPath             = "$OutDirRoot\$Name"
        outDir               = "$OutDirRoot\$Name"
        ram                  = $MemoryLayout.RamSize
        rom                  = $MemoryLayout.RomSize
        incDirs              = @()
        libDirs              = @()
        defines              = @()
        sourceList           = @()
        alwaysInBuildSources = @()
        sourceParams         = @{}
        options              = [ordered]@{
            version          = 4
            afterBuildTasks  = @()
            'asm-compiler'   = @{}
            beforeBuildTasks = @()
            'c/cpp-compiler' = Copy-OrderedMap -Source $Ac5CompilerOptions
            global           = $globalOpts
            linker           = $linkerOpts
        }
        env                  = [ordered]@{
            KEIL_OUTPUT_DIR         = 'Objects'
            KEIL_OUTPUT_NAME        = 'template'
            workspaceFolder         = $ProjectRoot
            workspaceFolderBasename = (Split-Path -Leaf $ProjectRoot)
            OutDir                  = (Join-Path $ProjectRoot "$OutDirRoot\$Name")
            OutDirRoot              = $OutDirRoot
            OutDirBase              = "$OutDirRoot\$Name"
            ProjectName             = $ProjectName
            ConfigName              = $Name
            ProjectRoot             = $ProjectRoot
            ExecutableName          = (Join-Path $ProjectRoot "$OutDirRoot\$Name\$ProjectName")
            ChipPackDir             = $PackDir
            ChipName                = $DeviceName
            SYS_Platform            = 'win32'
            SYS_DirSep              = '\'
            SYS_DirSeparator        = '\'
            SYS_PathSep             = ';'
            SYS_PathSeparator       = ';'
            SYS_EOL                 = "`r`n"
            EIDE_BUILDER_DIR        = if ($EideExtDir) { Join-Path $EideExtDir 'res\tools\win32\unify_builder' } else { '' }
            EIDE_MSYS               = $msysDir
            EIDE_PY3_CMD            = $py3Cmd
            ToolchainRoot           = $armccDir
        }
        sysPaths             = @()
    }
}

function Ensure-BuilderFiles {
    param(
        [string]$Name,
        [System.Collections.IDictionary]$Info,
        [string]$EideExtDir
    )

    $outDirRel = "$OutDirRoot\$Name"
    $outDirAbs = Join-Path $ProjectRoot $outDirRel
    if ($Clean -and (Test-Path $outDirAbs)) {
        Remove-Item -Path $outDirAbs -Recurse -Force
    }
    if (-not (Test-Path $outDirAbs)) {
        New-Item -ItemType Directory -Force -Path $outDirAbs | Out-Null
    }

    $sctPath = Join-Path $outDirAbs "$ProjectName.sct"
    $romStartSct = '0x{0:X8}' -f $MemoryLayout.RomStart
    $romSizeSct = '0x{0:X8}' -f $MemoryLayout.RomSize
    $ramStartSct = '0x{0:X8}' -f $MemoryLayout.RamStart
    $ramSizeSct = '0x{0:X8}' -f $MemoryLayout.RamSize
    $sctContent = @"
; ******************************************************************
; *** Scatter-Loading Description File generated by flash.ps1    ***
; ******************************************************************

LR_IROM1 $romStartSct $romSizeSct {
	ER_IROM1 $romStartSct $romSizeSct {
		*.o (RESET, +First) 
		*(InRoot`$`$Sections) 
		.ANY (+RO) 
		.ANY (+XO) 
	}
	RW_IRAM1 $ramStartSct $ramSizeSct {
		.ANY (+RW +ZI) 
	}
}
"@
    $writeSct = $true
    if (Test-Path $sctPath) {
        $existingSct = [System.IO.File]::ReadAllText($sctPath, [System.Text.Encoding]::ASCII)
        if ($existingSct -eq ($sctContent + "`r`n")) {
            $writeSct = $false
        }
    }
    if ($writeSct) {
        [System.IO.File]::WriteAllText($sctPath, ($sctContent + "`r`n"), [System.Text.Encoding]::ASCII)
    }

    $paramsPath = Join-Path $outDirAbs 'builder.params'
    # 始终按当前目标与项目结构重新生成干净的 builder.params，避免旧构建或其他目标残留字段污染
    $cfg = New-DefaultBuilderParams -Name $Name -EideExtDir $EideExtDir

    # 按目标扫描 5 层源码目录（third_party/bsp/drivers/services/apps，与 .eide/eide.yml 保持一致）
    $excludes = @(($CommonExcludes + $Info.Excludes) | ForEach-Object { $_.TrimEnd('/') })
    $sources = New-Object System.Collections.Generic.List[string]
    foreach ($dir in $SrcDirs) {
        $fullDir = Join-Path $ProjectRoot $dir
        if (-not (Test-Path $fullDir)) { continue }
        Get-ChildItem -Path $fullDir -Recurse -File | Where-Object {
            $_.Extension -in @('.c', '.s', '.S')
        } | ForEach-Object {
            $rel = $_.FullName.Substring($ProjectRoot.Length + 1).Replace('\', '/')
            $excluded = $false
            foreach ($ex in $excludes) {
                if ($rel -eq $ex -or $rel.StartsWith("$ex/")) {
                    $excluded = $true
                    break
                }
            }
            if (-not $excluded) {
                $sources.Add($rel)
            }
        }
    }
    $sources.Sort([System.StringComparer]::Ordinal)

    $incDirs = @($CommonIncDirs + $Info.IncDirs)

    $sctUnix = $sctPath.Replace('\', '/')
    $cfg.name = $ProjectName
    $cfg.target = $Name
    $cfg.dumpPath = $outDirRel
    $cfg.outDir = $outDirRel
    $cfg.rootDir = $ProjectRoot
    $cfg.incDirs = $incDirs
    $cfg.defines = @($CommonDefines + $Info.Macro)
    $cfg.sourceList = $sources.ToArray()
    $cfg.options.linker.'link-scatter' = @("`"$sctUnix`"")
    $cfg.env.workspaceFolder = $ProjectRoot
    $cfg.env.ProjectRoot = $ProjectRoot
    $cfg.env.ProjectName = $ProjectName
    $cfg.env.OutDir = $outDirAbs
    $cfg.env.OutDirBase = $outDirRel
    $cfg.env.ConfigName = $Name
    $cfg.env.ExecutableName = Join-Path $outDirAbs $ProjectName

    if ($EideExtDir) {
        $cfg.toolchainCfgFile = Join-Path $EideExtDir 'res\data\models\arm.v5.model.json'
        $cfg.env.EIDE_BUILDER_DIR = Join-Path $EideExtDir 'res\tools\win32\unify_builder'
    }

    $jsonText = $cfg | ConvertTo-Json -Depth 12
    [System.IO.File]::WriteAllText($paramsPath, $jsonText, (New-Object System.Text.UTF8Encoding($false)))
    return $paramsPath
}

function Invoke-BuildTarget {
    param(
        [string]$Name,
        [string]$BuilderExe,
        [string]$EideExtDir
    )

    $info = $TargetMap[$Name]
    Write-Host ""
    Write-Host "================ [BUILD] $Name ($($info.Macro)) ================" -ForegroundColor Cyan
    $paramsPath = Ensure-BuilderFiles -Name $Name -Info $info -EideExtDir $EideExtDir

    Push-Location $ProjectRoot
    try {
        & $BuilderExe -p $paramsPath
        if ($LASTEXITCODE -ne 0) {
            throw "编译 $Name 失败（退出码 $LASTEXITCODE）。"
        }
    } finally {
        Pop-Location
    }
}

function Invoke-FlashTarget {
    param(
        [string]$Name,
        [string]$OpenOcdExe
    )

    $info = $TargetMap[$Name]
    $hexRel = "build/$Name/$ProjectName.hex"
    $hexAbs = Join-Path $ProjectRoot "build\$Name\$ProjectName.hex"
    if (-not (Test-Path $hexAbs)) {
        throw "未找到待烧录固件：$hexAbs（请先编译）。"
    }

    Write-Host ""
    Write-Host "================ [FLASH] $Name -> $($info.ProbeLabel) ================" -ForegroundColor Green

    Push-Location $ProjectRoot
    try {
        if (-not $SkipBoardCheck) {
            Write-Host "[检查] 正在校验目标板卡内核修订号（预期: $($info.ExpectedCpu)）..." -ForegroundColor Yellow
            $prevErrPref = $ErrorActionPreference
            $ErrorActionPreference = 'Continue'
            try {
                $probeLines = & $OpenOcdExe -s $ProjectRoot -f $info.Cfg -f target/stm32f1x.cfg -c "init; shutdown" 2>&1
                $probeExit = $LASTEXITCODE
            } finally {
                $ErrorActionPreference = $prevErrPref
            }
            $probeText = ($probeLines | Out-String)
            if ($probeExit -ne 0) {
                Write-Host $probeText -ForegroundColor Red
                throw "无法通过 $($info.ProbeLabel) 连接到 $Name 板卡，请检查 USB 与 SWD 接线。"
            }
            if ($probeText -notmatch [regex]::Escape($info.ExpectedCpu)) {
                Write-Host $probeText -ForegroundColor Red
                throw "防呆拦截：$Name 对应的 ST-Link 检测到非预期芯片（预期 $($info.ExpectedCpu)），可能两根 ST-Link 杜邦线插反了！如已更换板卡，可加 -SkipBoardCheck 跳过校验。"
            }
            Write-Host "[检查通过] 确认为 $($info.ExpectedCpu)。" -ForegroundColor Green
        }

        $prevErrPref = $ErrorActionPreference
        $ErrorActionPreference = 'Continue'
        try {
            & $OpenOcdExe -s $ProjectRoot -f $info.Cfg -f target/stm32f1x.cfg `
                -c "program `"$hexRel`" verify" `
                -c "reset run" `
                -c "exit"
            $flashExit = $LASTEXITCODE
        } finally {
            $ErrorActionPreference = $prevErrPref
        }
        if ($flashExit -ne 0) {
            throw "烧录 $Name 失败（退出码 $flashExit）。"
        }
        Write-Host "[成功] $Name 固件已烧录并校验通过！" -ForegroundColor Green
    } finally {
        Pop-Location
    }
}

if ($BuildOnly -and $NoBuild) {
    throw '参数冲突：-BuildOnly 与 -NoBuild 不能同时使用。'
}

if ($SyncEide) {
    Sync-EideConfig
    $syncOnly = -not ($PSBoundParameters.ContainsKey('Target') -or $BuildOnly -or $NoBuild -or $Clean -or $SkipBoardCheck)
    if ($syncOnly) {
        return
    }
}

$eideExtDir = Get-ChildItem -Path "$env:USERPROFILE\.vscode\extensions\cl.eide-*" -Directory -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName

$builderExe = $null
if (-not $NoBuild) {
    $builderExe = Find-ToolPath -Label 'EIDE unify_builder.exe' -Patterns @(
        "$env:USERPROFILE\.vscode\extensions\cl.eide-*\res\tools\win32\unify_builder\unify_builder.exe"
    )
}

$openOcdExe = $null
if (-not $BuildOnly) {
    $openOcdExe = Find-ToolPath -Label 'OpenOCD' -Patterns @(
        "$env:USERPROFILE\.eide\tools\openocd*\bin\openocd.exe"
    )
}

function Merge-CompileCommands {
    $merged = New-Object System.Collections.Generic.List[object]
    $seenFiles = @{}

    foreach ($tName in $TargetMap.Keys) {
        $ccPath = Join-Path $ProjectRoot "$OutDirRoot\$tName\compile_commands.json"
        if (-not (Test-Path -LiteralPath $ccPath)) { continue }
        try {
            $entries = Get-Content -Raw -Encoding UTF8 $ccPath | ConvertFrom-Json
            foreach ($entry in @($entries)) {
                if ($entry -and $entry.file) {
                    $fileKey = [string]$entry.file
                    if (-not $seenFiles.ContainsKey($fileKey)) {
                        $seenFiles[$fileKey] = $true
                        $merged.Add($entry)
                    }
                }
            }
        } catch {}
    }

    if ($merged.Count -gt 0) {
        $outDirAbs = Join-Path $ProjectRoot $OutDirRoot
        if (-not (Test-Path -LiteralPath $outDirAbs)) {
            New-Item -ItemType Directory -Force -Path $outDirAbs | Out-Null
        }
        $mergedPath = Join-Path $outDirAbs 'compile_commands.json'
        $jsonText = ConvertTo-Json -InputObject $merged.ToArray() -Depth 6 -Compress
        [System.IO.File]::WriteAllText($mergedPath, $jsonText, (New-Object System.Text.UTF8Encoding($false)))
    }
}

$targetsToRun = if ($Target -eq 'all') { @($TargetMap.Keys) } else { @($Target) }

foreach ($t in $targetsToRun) {
    if (-not $NoBuild) {
        Invoke-BuildTarget -Name $t -BuilderExe $builderExe -EideExtDir $eideExtDir
    }
    if (-not $BuildOnly) {
        Invoke-FlashTarget -Name $t -OpenOcdExe $openOcdExe
    }
}

if (-not $NoBuild) {
    Merge-CompileCommands
}

Write-Host ""
Write-Host "全部完成 ($Target)。" -ForegroundColor Cyan
