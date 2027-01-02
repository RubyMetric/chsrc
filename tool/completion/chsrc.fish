# ---------------------------------------------------------------
# SPDX-License-Identifier: GPL-3.0-or-later
# ---------------------------------------------------------------
# Shell File    : chsrc.fish
# File Authors  : @1208nn
# Created On    : <2027-01-02>
# Last Modified : <2027-01-02>
#
# chsrc 的 Fish 自动补全脚本
#
# 临时启用 (仅当前终端):
#     source tool/completion/chsrc.fish
#
# 永久启用:
#     cp tool/completion/chsrc.fish ~/.config/fish/completions/
#
# 或由包管理器安装到 /usr/share/fish/vendor_completions.d/
# ---------------------------------------------------------------

# 返回命令行中 chsrc 之后的非选项参数。
#
# Fish 传入的 commandline 可能包含 sudo 等前缀，因此先定位 chsrc 本身。
# -scope 的参数值不是子命令，需要跳过。
function __chsrc_args
    set -l tokens (commandline -opc)
    set -l start 1

    for i in (seq (count $tokens))
        set -l base (string replace -r '^.*/' '' -- $tokens[$i])
        if test "$base" = chsrc -o "$base" = chsrc.exe
            set start (math $i + 1)
            break
        end
    end

    set -l skip_next 0
    for i in (seq $start (count $tokens))
        set -l token $tokens[$i]

        if test $skip_next -eq 1
            set skip_next 0
            continue
        end

        if test "$token" = '-scope'
            set skip_next 1
            continue
        end

        if string match -q -- '-*' $token
            continue
        end

        printf '%s\n' $token
    end
end

function __chsrc_needs_command
    set -l args (__chsrc_args)
    test (count $args) -eq 0
end

function __chsrc_needs_target
    set -l args (__chsrc_args)
    test (count $args) -eq 1; or return 1
    contains -- $args[1] list ls l set s get g measure mea m cesu ce c reset rest r
end

function __chsrc_needs_list_word
    set -l args (__chsrc_args)
    test (count $args) -eq 1; or return 1
    contains -- $args[1] list ls l
end

function __chsrc_needs_mirror
    set -l args (__chsrc_args)
    test (count $args) -eq 2; or return 1
    contains -- $args[1] set s measure mea m cesu ce c
end

# -scope 后面需要补全作用域，而不是补全命令或目标
function __chsrc_after_scope
    set -l tokens (commandline -opc)
    test (count $tokens) -gt 0; and test "$tokens[-1]" = '-scope'
end

# 以下函数输出 "值<TAB>说明"，Fish 会把 Tab 后的内容显示在补全菜单中。
function __chsrc_commands
    printf '%s\t%s\n' \
        help 'show help (aliases: h, -h, -help, --help)' \
        issue 'show related issue links (aliases: issues, isue, i)' \
        list 'list mirrors or supported targets (aliases: ls, l)' \
        measure 'measure all sources for a target (aliases: mea, m, cesu, ce, c)' \
        get 'show the current source for a target (alias: g)' \
        set 'change the source for a target (alias: s)' \
        reset 'reset a target to its upstream source (aliases: rest, r)' \
        version 'show version information (aliases: ver, -v, -version, --version)'
end

function __chsrc_list_words
    printf '%s\t%s\n' \
        mirrors 'list all mirror sites' \
        mirror 'list all mirror sites' \
        targets 'list all supported targets' \
        target 'list all supported targets' \
        targetes 'list all supported targets' \
        os 'list supported operating systems' \
        lang 'list supported languages and package managers' \
        pl 'list supported languages and package managers' \
        language 'list supported languages and package managers' \
        ware 'list supported software' \
        software 'list supported software'
end

function __chsrc_scope_words
    printf '%s\t%s\n' \
        default 'use the scope selected by the recipe' \
        project 'change the current project only' \
        user 'change the current user only' \
        system 'change the whole system'
end

function __chsrc_options
    printf '%s\t%s\n' \
        -dry 'simulate changes without executing them' \
        -ipv6 'use IPv6 for speed measurements' \
        -en 'use English output (alias: -english)' \
        -english 'use English output' \
        -no-color 'disable colored output (alias: -no-colour)' \
        -no-colour 'disable colored output' \
        -verbose 'show verbose output' \
        -local 'deprecated: use -scope=project instead' \
        -scope 'set scope (default, project, user, system)' \
        -scope= 'set scope (default, project, user, system)' \
        -scope=default 'use the scope selected by the recipe' \
        -scope=project 'change the current project only' \
        -scope=user 'change the current user only' \
        -scope=system 'change the whole system' \
        -h 'show help (aliases: -help, --help)' \
        -help 'show help' \
        --help 'show help' \
        -v 'show version information (alias: -version, --version)' \
        -version 'show version information' \
        --version 'show version information'
end

# 目标别名应与 src/recipe/menu.c 中注册的菜单以及各 recipe 的
# def_target() 声明保持一致。
function __chsrc_targets_lang
    printf '%s\n' \
        gem ruby rb rubygem rubygems bundler \
        py python \
        pip poetry pdm rye \
        uv uv-pypi-index uv-python-build \
        js javascript node nodejs \
        bun npm yarn pnpm nvm \
        perl cpan \
        php composer \
        lua luarocks \
        go golang goproxy \
        rust cargo crate crates rustup \
        java maven mvn maven-daemon mvnd gradle \
        clojure clojars cloj lein \
        dart pub flutter \
        nuget net .net dotnet \
        haskell cabal stack hackage \
        ocaml opam \
        r cran julia
end

function __chsrc_targets_os
    printf '%s\n' \
        ubuntu zorinos linuxmint debian \
        fedora opensuse opensuse-leap opensuse-tumbleweed \
        kali msys2 msys \
        arch archlinux archlinuxcn archcn manjaro omarchy \
        gentoo rocky rockylinux alma almalinux \
        alpine voidlinux solus trisquel linuxlite \
        ros ros2 raspi raspberrypi armbian \
        openwrt opkg LEDE \
        termux openkylin openeuler anolis openanolis deepin \
        freebsd netbsd openbsd
end

function __chsrc_targets_ware
    printf '%s\n' \
        winget \
        brew homebrew \
        cocoa cocoapods cocoapod \
        docker dockerhub \
        flatpak flathub \
        nix guix \
        emacs elpa \
        latex ctan tex texlive miktex tlmgr mpm \
        conda anaconda \
        huggingface-cli huggingface hf
end

# chsrc 的参数是目标名、镜像站代码或 URL，不需要补全文件名
complete -c chsrc -f

complete -c chsrc -n '__chsrc_needs_command; and not __chsrc_after_scope' -a '(__chsrc_commands)'
complete -c chsrc -f -n '__chsrc_needs_list_word' -a '(__chsrc_list_words)'

complete -c chsrc -f -n '__chsrc_needs_target' -a '(__chsrc_targets_lang)' -d 'language / package manager'
complete -c chsrc -f -n '__chsrc_needs_target' -a '(__chsrc_targets_os)' -d 'operating system'
complete -c chsrc -f -n '__chsrc_needs_target' -a '(__chsrc_targets_ware)' -d 'software'

complete -c chsrc -f -n '__chsrc_needs_mirror' -a first -d 'use the first source declared by the recipe'
complete -c chsrc -f -n '__chsrc_needs_mirror' -a upstream -d 'use the upstream default source'

complete -c chsrc -n 'not __chsrc_after_scope' -a '(__chsrc_options)'
complete -c chsrc -f -n '__chsrc_after_scope' -a '(__chsrc_scope_words)'
