#!/usr/bin/env perl
# Uji TodoMVC WASM di Firefox: tambah, toggle, filter, dan hapus selesai.
use strict;
use warnings;
$| = 1;
use FindBin;
use File::Spec;
use IO::Socket::INET;
use JSON::PP;
use Firefox::Marionette;

my $root = File::Spec->rel2abs(File::Spec->catdir($FindBin::Bin, '..', '..'));
my $project = File::Spec->catdir($FindBin::Bin, '..', '..', 'examples', 'web-reactive', 'todo');
my $port = 8081;
my $url = "http://127.0.0.1:$port/";
my ($server_pid, $fx);

END {
    my $status = $?;
    eval { $fx->quit(); } if $fx;
    if ($server_pid) { kill 'TERM', $server_pid; waitpid $server_pid, 0; }
    $? = $status;
}

sub find_firefox {
    for my $env (qw(RUPA_FIREFOX_BIN FIREFOX_BIN FIREFOX)) {
        my $bin = $ENV{$env};
        return $bin if $bin && -x $bin;
    }
    for my $name (qw(firefox-esr firefox)) {
        for my $dir (split /:/, $ENV{PATH} // '') {
            my $bin = File::Spec->catfile($dir, $name);
            return $bin if -x $bin;
        }
    }
    for my $bin (qw(/usr/bin/firefox-esr /usr/bin/firefox /snap/bin/firefox)) {
        return $bin if -x $bin;
    }
    return undef;
}

my $firefox = find_firefox();
die "FAIL | Firefox binary tidak ditemukan\n" unless $firefox;

$server_pid = fork();
die "fork: $!" unless defined $server_pid;
if (!$server_pid) {
    chdir $project or exit 127;
    exec File::Spec->catfile($root, 'bin', 'rupa'), 'go', 'dev';
    exit 127;
}

my $up = 0;
for (1 .. 150) {
    my $sock = IO::Socket::INET->new(
        PeerAddr => '127.0.0.1', PeerPort => $port, Proto => 'tcp', Timeout => 1);
    if ($sock) { close $sock; $up = 1; last; }
    select undef, undef, undef, 0.1;
}
die "FAIL | TodoMVC server tidak siap\n" unless $up;

$ENV{MOZ_HEADLESS} = 1;
$ENV{MOZ_DISABLE_CONTENT_SANDBOX} = 1;
$ENV{MOZ_DISABLE_GMP_SANDBOX} = 1;
$ENV{MOZ_DISABLE_RDD_SANDBOX} = 1;
$ENV{MOZ_DISABLE_SOCKET_PROCESS_SANDBOX} = 1;
$fx = Firefox::Marionette->new(binary => $firefox, visible => 0);
$fx->go($url);

sub js {
    my ($code) = @_;
    return eval { $fx->script($code) };
}

my $fail = 0;
sub ok {
    my ($cond, $name, $detail) = @_;
    if ($cond) { print "PASS | $name\n"; }
    else {
        print "FAIL | $name", (defined $detail ? " ($detail)" : ""), "\n";
        $fail = 1;
    }
}

my $ready = 0;
for (1 .. 100) {
    my $hydrated = js('return document.querySelector("#app")?.getAttribute("data-rupa-ready") === "true"');
    if ($hydrated) { $ready = 1; last; }
    select undef, undef, undef, 0.1;
}
my $startup = js('return JSON.stringify({html:document.querySelector("#app")?.innerHTML||"",error:document.querySelector("#rupa-error")?.textContent||""})');
ok($ready, 'TodoMVC hydrate siap', $startup);

js('var input=document.querySelector(\'[id="@new-todo"]\'); input.value="Alpha"; document.querySelector(\'[id="@add"]\').click();');
select undef, undef, undef, 0.5;
my $added = js('return JSON.stringify({count:document.querySelectorAll(\'[id="@todos"] li\').length,text:document.querySelector(\'[id="@todos"] li\')?.textContent||"",error:document.querySelector("#rupa-error")?.textContent||""})');
my $got = JSON::PP->new->decode($added // '{}');
ok(($got->{count} // 0) == 1, 'Tambah menampilkan satu item', $added);
ok(($got->{text} // '') =~ /Alpha/, 'Teks item Alpha terlihat', $added);

js('document.querySelector(\'[id="@todos"] li button.small\').click();');
select undef, undef, undef, 0.5;
my $toggled = js('return JSON.stringify({done:document.querySelector(\'[id="@todos"] li\')?.classList.contains("done"),open:document.querySelector(\'[id="@open"]\')?.textContent||""})');
$got = JSON::PP->new->decode($toggled // '{}');
ok($got->{done}, 'Toggle menandai item selesai');

js('document.querySelector(\'[id="@clear"]\').click();');
select undef, undef, undef, 0.5;
my $cleared = js('return JSON.stringify({count:document.querySelectorAll(\'[id="@todos"] li\').length,open:document.querySelector(\'[id="@open"]\')?.textContent||"",error:document.querySelector("#rupa-error")?.textContent||""})');
$got = JSON::PP->new->decode($cleared // '{}');
ok(($got->{count} // 0) == 0, 'Hapus selesai menghapus item', $cleared);

js('var input=document.querySelector(\'[id="@new-todo"]\'); for (const name of ["Alpha","Beta","Gamma"]) { input.value=name; document.querySelector(\'[id="@add"]\').click(); }');
select undef, undef, undef, 0.5;
js('document.querySelector(\'[id="@todos"] li button.small\').click();');
select undef, undef, undef, 0.5;
my $all_filter = js('return JSON.stringify(Array.from(document.querySelectorAll(\'[id="@todos"] li\')).map(li => ({text:li.querySelector("span")?.textContent,done:li.classList.contains("done")})))');
my $all_items = JSON::PP->new->decode($all_filter // '[]');
ok(@$all_items == 3 && $all_items->[0]{text} eq 'Alpha' && $all_items->[0]{done}
    && $all_items->[1]{text} eq 'Beta' && !$all_items->[1]{done}
    && $all_items->[2]{text} eq 'Gamma' && !$all_items->[2]{done},
    'Tombol selesai di Semua hanya mengubah item yang diklik', $all_filter);

js('document.querySelector(\'[id="@filter-active"]\').click();');
select undef, undef, undef, 0.5;
js('document.querySelector(\'[id="@todos"] li button.small\').click();');
select undef, undef, undef, 0.5;
my $active_filter = js('return JSON.stringify(Array.from(document.querySelectorAll(\'[id="@todos"] li\')).map(li => ({text:li.querySelector("span")?.textContent,done:li.classList.contains("done")})))');
my $active_items = JSON::PP->new->decode($active_filter // '[]');
ok(@$active_items == 1 && $active_items->[0]{text} eq 'Gamma' && !$active_items->[0]{done},
    'Tombol selesai di Aktif mengubah item yang dipilih', $active_filter);

js('document.querySelector(\'[id="@clear"]\').click();');
select undef, undef, undef, 0.5;
my $remaining = js('return JSON.stringify(Array.from(document.querySelectorAll(\'[id="@todos"] li\')).map(li => li.querySelector("span")?.textContent))');
my $remaining_items = JSON::PP->new->decode($remaining // '[]');
ok(@$remaining_items == 1 && $remaining_items->[0] eq 'Gamma',
    'Hapus selesai tetap menyisakan item aktif', $remaining);

js('var input=document.querySelector(\'[id="@new-todo"]\'); input.value="Delta"; document.querySelector(\'[id="@add"]\').click();');
select undef, undef, undef, 0.5;
js('document.querySelector(\'[id="@todos"] li button.danger\').click();');
select undef, undef, undef, 0.5;
my $removed = js('return JSON.stringify(Array.from(document.querySelectorAll(\'[id="@todos"] li\')).map(li => li.querySelector("span")?.textContent))');
my $remaining_after_remove = JSON::PP->new->decode($removed // '[]');
ok(@$remaining_after_remove == 1 && $remaining_after_remove->[0] eq 'Delta',
    'Hapus menghapus item yang dipilih', $removed);

print $fail ? "todo browser: FAIL\n" : "todo browser: OK\n";
exit $fail;
