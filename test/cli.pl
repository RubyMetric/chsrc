#!/usr/bin/env perl
# ---------------------------------------------------------------
# Test File     : cli.pl
# Test Authors  : @ccmywish
# Contributors  : Nil Null <nil@null.org>
# Created On    : <2024-06-05>
# Last Modified : <2026-12-09>
#
# 测试 chsrc 可执行文件
#
#    $ perl test/cli.pl
#
#    $ perl test/cli.pl fastcheck
# ---------------------------------------------------------------

=encoding utf8

本文件可以使用

    $ podchecker .test\cli.pl

来检查 Pod 语法

    $ pod2html .\test\cli.pl > CLI.html

来生成 HTML 文件

    $ pod2markdown .\test\cli.pl > CLI.md

来生成 Markdown 文件

=over

=item C<=end> 的时候前面必须给一个空行，否则 podchecker 不认

=item 每一个 Pod block 必须用 C<=cut> 来终结，否则 VS Code 会把后续内容全部认为是 Pod

=back
=cut


use v5.42;
use utf8;
# v5.38 还不用强制 utf8，现在代码里（包括注释）只要有其他字符，都必须强制使用 utf8
use Test::More;
use File::Temp qw(tempdir);
# `` 执行命令以后，返回的全部是字节流，而不是字符串，
# chsrc 已经输出的是 UTF-8 字符串了，所以我们在这里需要
# 设置该选项，将这些字节流编码为 UTF-8 才能得到我们想要的结果
use open qw(:std :encoding(UTF-8));

=begin comment

注意:

    `./chsrc`

在 Windows 上也是可以正常执行的，Perl 应该是内部进行了转换。然而，下面这一行却会报错：

    `./chsrc get -no-color 2>&1`

2>&1重定向虽然在 Windows CMD 中是正确的，但是在 Perl 中执行，却会反而把 ./chsrc 的问题给报出来。
因此，我们需要对执行的命令进行处理

=end comment
=cut

my $CHSRC = ($^O eq 'MSWin32') ? '.\chsrc' : './chsrc';

my $version_str_cn = qr|chsrc .*\r?\n\r?\nCopyright .*\r?\n许可证 GPLv3\+：GNU GPL 第 3 版或更高版本|;
like `$CHSRC -v`,         $version_str_cn,  'chsrc -v';
like `$CHSRC --version`,  $version_str_cn,  'chsrc --version';
like `$CHSRC version`,    $version_str_cn,  'chsrc version';

my $version_str_en = qr|chsrc .*\r?\n\r?\nCopyright .*\r?\nLicense GPLv3\+: GNU GPL version 3 or later|;
like `$CHSRC -v -en`,     $version_str_en,  'chsrc -v -en';
like `$CHSRC -en -v`,     $version_str_en,  'chsrc -en -v';
like `$CHSRC --version -en`,  $version_str_en,  'chsrc --version -en';
like `$CHSRC -en --version`,  $version_str_en,  'chsrc -en --version';
like `$CHSRC version -en`,    $version_str_en,  'chsrc version -en';

my $help_str = qr/^   (help|list|get|set|reset)/m;
like `$CHSRC -h`,     $help_str,    'chsrc -h';
like `$CHSRC --help`, $help_str,    'chsrc --help';
like `$CHSRC help`,   $help_str,    'chsrc help';
like `$CHSRC`,        $help_str,    'chsrc';


=begin comment

测试 chsrc list

=end comment
=cut
my $list_str = qr/mirrorz\s*MirrorZ\s*.*\n\s*tuna\s*TUNA/;
like `$CHSRC ls`,            $list_str,    'chsrc ls';
like `$CHSRC list mirrors`,  $list_str,    'chsrc list mirrors';
like `$CHSRC list os`,    qr/netbsd\s*openbsd/,   'chsrc list os';
like `$CHSRC list ware`,  qr/brew\s*homebrew/,   'chsrc list ware';


=begin comment

测试 chsrc get

=end comment
=cut
my $get_null = qr/chsrc: 请提供想要查看源的目标名/u;
like `$CHSRC get -no-color 2>&1`,  $get_null,    'chsrc get -no-color';

my $fake_target_name = qr/暂不支持的换源目标/;
like `$CHSRC get fake_target_name 2>&1`,  $fake_target_name, 'chsrc get fake_target_name';





=begin comment

测试 combo target

=end comment
=cut

my $URL = 'https://abc.com/';

# uv combo
my $set_uv_abcd = qr/该 combo target 的所有子目标都不支持你指定的镜像站/;
like `$CHSRC set uv abcd 2>&1`,  $set_uv_abcd, 'chsrc set uv abcd';

my $set_uv_url = qr/该 combo target 不支持用户自定义源/;
like `$CHSRC set uv $URL 2>&1`,  $set_uv_url, "chsrc set uv $URL";

# 用户自定义的 URL 中不能含有 shell 特殊字符
my $unsafe_url = 'https://abc.com/;echo';
like `$CHSRC set npm "$unsafe_url" 2>&1`,      qr/URL 中不能含有空格、引号/,   "chsrc set npm $unsafe_url";
like `$CHSRC set -en npm "$unsafe_url" 2>&1`,  qr/The URL must not contain/,  "chsrc set -en npm $unsafe_url";

# js combo
my $set_js_url = qr/最后更新.*\n最后更新.*\n最后更新/;
# 如果有 npm, yarn, pnpm 这三个子目标，再打开此测试
# like `$CHSRC set js $URL`,  $set_js_url, "chsrc set js $URL";

my $measure_js = qr/js 由以下3个子目标组成.*\r?\nnpm\r?\nyarn\r?\npnpm/;
like `$CHSRC measure -no-color js`, $measure_js, 'chsrc measure -no-color js';

my $list_js = qr/最后更新.*最后更新.*最后更新.*/s;
like `$CHSRC list -no-color js`, $list_js, 'chsrc list -no-color js';

like `$CHSRC set -scope 2>&1`,                 qr/缺少参数/,       'chsrc set -scope missing arg';





=begin comment

测试 Dry Run

=end comment
=cut
my $dry_set_npm = qr/npm config set registry.*Dry Run: 未做任何修改/s;
like `$CHSRC set -dry -no-color npm 2>&1`,  $dry_set_npm, 'chsrc set -dry npm';
like `$CHSRC set npm -dry -no-color 2>&1`,  $dry_set_npm, 'chsrc set npm -dry';
like `$CHSRC -dry set npm -no-color 2>&1`,  $dry_set_npm, 'chsrc -dry set npm';

my $dry_scope_err = qr/-dry 仅适用于 `set` 和 `reset` 命令/;
like `$CHSRC get -dry -no-color npm 2>&1`,      $dry_scope_err, 'chsrc get -dry rejected';
like `$CHSRC measure -dry -no-color npm 2>&1`,  $dry_scope_err, 'chsrc measure -dry rejected';

=begin comment

Cargo 的 Dry Run 不得删除已有配置文件

=end comment
=cut
my $dry_root = tempdir (CLEANUP => 1);
my $dry_bin = "$dry_root/bin";
my $dry_cargo_home = "$dry_root/cargo-home";
mkdir $dry_bin        or die "$dry_bin: $!";
mkdir $dry_cargo_home or die "$dry_cargo_home: $!";
my $dry_cargo_config = "$dry_cargo_home/config.toml";

open (my $dry_fh, '>', $dry_cargo_config) or die $!;
print $dry_fh "[source.crates-io]\nreplace-with = \"tuna\"\n";
close $dry_fh;

my $fake_cargo = $^O eq 'MSWin32' ? "$dry_bin/cargo.bat" : "$dry_bin/cargo";
open ($dry_fh, '>', $fake_cargo) or die $!;
if ($^O eq 'MSWin32') {
    print $dry_fh "\@echo off\r\nexit /b 0\r\n";
} else {
    print $dry_fh "#!/bin/sh\nexit 0\n";
}
close $dry_fh;
chmod 0755, $fake_cargo unless $^O eq 'MSWin32';

my $path_sep = $^O eq 'MSWin32' ? ';' : ':';
{
    local $ENV{PATH} = "$dry_bin$path_sep$ENV{PATH}";
    local $ENV{CARGO_HOME} = $dry_cargo_home;
    like `$CHSRC set -dry -no-color cargo 2>&1`, qr/Dry Run: 未做任何修改/, 'chsrc set -dry cargo';
}
ok (-e $dry_cargo_config,        'cargo config not deleted by dry run');
ok (! -e "$dry_cargo_config.bak", 'cargo dry run does not create backup');


if ((defined $ARGV[0]) && ($ARGV[0] eq 'fastcheck')) {
    say "Fast checking, done testing.";
    done_testing;
    exit 0;
}

my $has_ruby = system 'ruby -v';
if ($has_ruby == 0) {
    say "Ruby exists. Go on testing.";
} else {
    say "No Ruby. End testing.";
    done_testing;
    exit 0;
}

my $get_ruby = qr/gem sources/;
like `$CHSRC get ruby`,   $get_ruby,  'chsrc get ruby';


=begin comment

测试 chsrc measure

=end comment
=cut
my $measure_ruby = qr/中国科学技术大学开源软件镜像/;
like `$CHSRC measure ruby`,  $measure_ruby,  'chsrc measure ruby';


=begin comment

测试 chsrc set 以及 chsrc reset

=end comment
=cut
my $set_ruby_abcd      = qr/镜像站.*不存在/;
my $set_ruby_first     = qr/全自动换源完成, 感谢镜像提供方/;
my $set_ruby           = qr/全自动换源完成, 感谢镜像提供方/;
my $reset_ruby         = qr/选中镜像站.*Upstream.*已重置为上游默认源/s;
my $set_ruby_locally   = qr/bundle config set --local/;

like `$CHSRC set ruby abcd 2>&1`,      $set_ruby_abcd,      'chsrc set ruby abcd';
like `$CHSRC set ruby first`,          $set_ruby_first,     'chsrc set ruby first';
like `$CHSRC set ruby`,                $set_ruby,           'chsrc set ruby';
like `$CHSRC reset ruby`,              $reset_ruby,         'chsrc reset ruby';
like `$CHSRC set -scope=project ruby first`,  $set_ruby_locally,  'chsrc set -scope=project ruby first';


done_testing;
