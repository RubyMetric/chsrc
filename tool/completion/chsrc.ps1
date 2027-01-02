# ---------------------------------------------------------------
# SPDX-License-Identifier: GPL-3.0-or-later
# ---------------------------------------------------------------
# Shell File    : chsrc.ps1
# File Authors  : @1208nn
# Contributors  : DeepSeek <https://chat.deepseek.com/>
#               |
# Created On    : <2027-01-02>
# Last Modified : <2027-01-02>
#
# chsrc 的 PowerShell 自动补全脚本
#
# 临时启用 (仅当前会话):
#     . ./tool/completion/chsrc.ps1
#
# 永久启用:
#     将下面一行加入 $PROFILE
#     . /path/to/chsrc.ps1
#
# 该脚本只调用 Register-ArgumentCompleter，不会修改任何配置。
# 需要 PowerShell 6.0 或更高版本（Register-ArgumentCompleter -Native）。
# ---------------------------------------------------------------

using namespace System.Management.Automation

$chsrcCompletionTargetsLang = @(
    'gem', 'ruby', 'rb', 'rubygem', 'rubygems', 'bundler'
    'py', 'python'
    'pip', 'poetry', 'pdm', 'rye'
    'uv', 'uv-pypi-index', 'uv-python-build'
    'js', 'javascript', 'node', 'nodejs'
    'bun', 'npm', 'yarn', 'pnpm', 'nvm'
    'perl', 'cpan'
    'php', 'composer'
    'lua', 'luarocks'
    'go', 'golang', 'goproxy'
    'rust', 'cargo', 'crate', 'crates', 'rustup'
    'java', 'maven', 'mvn', 'maven-daemon', 'mvnd', 'gradle'
    'clojure', 'clojars', 'cloj', 'lein'
    'dart', 'pub', 'flutter'
    'nuget', 'net', '.net', 'dotnet'
    'haskell', 'cabal', 'stack', 'hackage'
    'ocaml', 'opam'
    'r', 'cran', 'julia'
)

$chsrcCompletionTargetsOs = @(
    'ubuntu', 'zorinos', 'linuxmint', 'debian'
    'fedora', 'opensuse', 'opensuse-leap', 'opensuse-tumbleweed'
    'kali', 'msys2', 'msys'
    'arch', 'archlinux', 'archlinuxcn', 'archcn', 'manjaro', 'omarchy'
    'gentoo', 'rocky', 'rockylinux', 'alma', 'almalinux'
    'alpine', 'voidlinux', 'solus', 'trisquel', 'linuxlite'
    'ros', 'ros2', 'raspi', 'raspberrypi', 'armbian'
    'openwrt', 'opkg', 'LEDE'
    'termux', 'openkylin', 'openeuler', 'anolis', 'openanolis', 'deepin'
    'freebsd', 'netbsd', 'openbsd'
)

$chsrcCompletionTargetsWare = @(
    'winget'
    'brew', 'homebrew'
    'cocoa', 'cocoapods', 'cocoapod'
    'docker', 'dockerhub'
    'flatpak', 'flathub'
    'nix', 'guix'
    'emacs', 'elpa'
    'latex', 'ctan', 'tex', 'texlive', 'miktex', 'tlmgr', 'mpm'
    'conda', 'anaconda'
    'huggingface-cli', 'huggingface', 'hf'
)

$chsrcCompletionListWords = @(
    'mirrors', 'mirror', 'targets', 'target', 'targetes'
    'os', 'lang', 'pl', 'language', 'ware', 'software'
)

$chsrcCompletionScopeWords = [ordered]@{
    default = 'use the scope selected by the recipe'
    project = 'change the current project only'
    user    = 'change the current user only'
    system  = 'change the whole system'
}

$chsrcCompleter = {
    param($wordToComplete, $commandAst, $cursorPosition)

    $text = $commandAst.Extent.Text
    $start = $commandAst.Extent.StartOffset
    $length = [Math]::Max(0, [Math]::Min($cursorPosition - $start, $text.Length))
    $fragment = $text.Substring(0, $length)

    $words = @()
    foreach ($word in ($fragment -split '\s+')) {
        if (-not $word) {
            continue
        }

        # 去掉用户已经输入的引号，方便按目标名/镜像站代码匹配。
        if ($word.Length -ge 2 -and
            (($word[0] -eq '"' -and $word[-1] -eq '"') -or
             ($word[0] -eq "'" -and $word[-1] -eq "'"))) {
            $word = $word.Substring(1, $word.Length - 2)
        }
        elseif ($word[0] -eq '"' -or $word[0] -eq "'") {
            $word = $word.Substring(1)
        }

        if ($word) {
            $words += $word
        }
    }

    # $wordToComplete 非空时，最后一个词就是正在补全的词，先去掉它。
    # 光标在空格之后时 $wordToComplete 为空，此时保留全部词，以便判断
    # 是否已经输入了目标名（下一个参数应该是镜像站代码）。
    if (-not [string]::IsNullOrEmpty($wordToComplete) -and $words.Count -gt 0) {
        if ($words.Count -gt 1) {
            $words = @($words[0..($words.Count - 2)])
        }
        else {
            $words = @()
        }
    }

    # 去掉 chsrc 之前的 sudo 等前缀。
    $commandIndex = -1
    for ($i = 0; $i -lt $words.Count; $i++) {
        if (($words[$i] -split '[\\/]')[-1] -in @('chsrc', 'chsrc.exe')) {
            $commandIndex = $i
            break
        }
    }

    if ($commandIndex -ge 0) {
        $words = @($words | Select-Object -Skip ($commandIndex + 1))
    }
    elseif ($words.Count -gt 0) {
        $words = @($words | Select-Object -Skip 1)
    }

    # 与 chsrc 的 CLI 解析保持一致：跳过选项和 -scope 的取值。
    $positional = @()
    $skipNext = $false
    foreach ($word in $words) {
        if ($skipNext) {
            $skipNext = $false
            continue
        }
        if ($word -eq '-scope') {
            $skipNext = $true
            continue
        }
        if ($word.StartsWith('-')) {
            continue
        }
        $positional += $word
    }

    $command = if ($positional.Count -ge 1) { $positional[0] } else { $null }
    $wordCount = $positional.Count
    $afterScope = $words.Count -gt 0 -and $words[-1] -eq '-scope'

    $items = [System.Collections.Generic.List[object]]::new()

    function Add-ChsrcItem {
        param($Values, $Tooltip, $Type)
        foreach ($value in $Values) {
            $items.Add(@{ Value = $value; Tooltip = $Tooltip; Type = $Type })
        }
    }

    if ($afterScope) {
        foreach ($name in $chsrcCompletionScopeWords.Keys) {
            Add-ChsrcItem $name $chsrcCompletionScopeWords[$name] ([CompletionResultType]::ParameterValue)
        }
    }
    elseif ($wordCount -eq 0) {
        $commands = [ordered]@{
            help    = 'show help (aliases: h, -h, -help, --help)'
            issue   = 'show related issue links (aliases: issues, isue, i)'
            list    = 'list mirrors or supported targets (aliases: ls, l)'
            measure = 'measure all sources for a target (aliases: mea, m, cesu, ce, c)'
            get     = 'show the current source for a target (alias: g)'
            set     = 'change the source for a target (alias: s)'
            reset   = 'reset a target to its upstream source (aliases: rest, r)'
            version = 'show version information (aliases: ver, -v, -version, --version)'
        }
        foreach ($name in $commands.Keys) {
            Add-ChsrcItem $name $commands[$name] ([CompletionResultType]::Command)
        }
    }
    elseif ($wordCount -eq 1) {
        if ($command -in @('list', 'ls', 'l')) {
            Add-ChsrcItem $chsrcCompletionListWords 'list targets or mirrors' ([CompletionResultType]::ParameterValue)
        }

        $targetCommands = @(
            'list', 'ls', 'l', 'set', 's', 'get', 'g', 'measure',
            'mea', 'm', 'cesu', 'ce', 'c', 'reset', 'rest', 'r'
        )
        if ($command -in $targetCommands) {
            Add-ChsrcItem $chsrcCompletionTargetsLang 'language / package manager' ([CompletionResultType]::ParameterValue)
            Add-ChsrcItem $chsrcCompletionTargetsOs 'operating system' ([CompletionResultType]::ParameterValue)
            Add-ChsrcItem $chsrcCompletionTargetsWare 'software' ([CompletionResultType]::ParameterValue)
        }
    }
    elseif ($wordCount -eq 2) {
        if ($command -in @('set', 's', 'measure', 'mea', 'm', 'cesu', 'ce', 'c')) {
            Add-ChsrcItem 'first' 'use the first source declared by the recipe' ([CompletionResultType]::ParameterValue)
            Add-ChsrcItem 'upstream' 'use the upstream default source' ([CompletionResultType]::ParameterValue)
        }
    }

    if (-not $afterScope) {
        $options = [ordered]@{
            '-dry'           = 'simulate changes without executing them'
            '-ipv6'          = 'use IPv6 for speed measurements'
            '-en'            = 'use English output (alias: -english)'
            '-english'       = 'use English output'
            '-no-color'      = 'disable colored output (alias: -no-colour)'
            '-no-colour'     = 'disable colored output'
            '-verbose'       = 'show verbose output'
            '-local'         = 'deprecated: use -scope=project instead'
            '-scope'         = 'set scope (default, project, user, system)'
            '-scope='        = 'set scope (default, project, user, system)'
            '-scope=default' = 'use the scope selected by the recipe'
            '-scope=project' = 'change the current project only'
            '-scope=user'    = 'change the current user only'
            '-scope=system'  = 'change the whole system'
            '-h'             = 'show help (aliases: -help, --help)'
            '-help'          = 'show help'
            '--help'         = 'show help'
            '-v'             = 'show version information (aliases: -version, --version)'
            '-version'       = 'show version information'
            '--version'      = 'show version information'
        }
        foreach ($name in $options.Keys) {
            Add-ChsrcItem $name $options[$name] ([CompletionResultType]::ParameterName)
        }
    }

    $prefix = [string]$wordToComplete
    if ($prefix.Length -ge 1 -and ($prefix[0] -eq '"' -or $prefix[0] -eq "'")) {
        $prefix = $prefix.Substring(1)
    }

    foreach ($item in $items) {
        if ($item.Value.StartsWith($prefix, [System.StringComparison]::OrdinalIgnoreCase)) {
            [CompletionResult]::new(
                $item.Value,
                $item.Value,
                $item.Type,
                $item.Tooltip
            )
        }
    }
}.GetNewClosure()

if ($PSVersionTable.PSVersion.Major -lt 6) {
    Write-Warning 'chsrc PowerShell completion requires PowerShell 6 or later.'
    return
}

Register-ArgumentCompleter -Native -CommandName chsrc, chsrc.exe -ScriptBlock $chsrcCompleter
