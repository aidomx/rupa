#!/usr/bin/env perl
# Uji dom.keyedApply di browser nyata: Firefox headless via Marionette.
#
#   perl tests/browser/run_keyed.pl
#
# Proyek uji ada di tests/browser/keyed. Skrip ini:
#   1. jalankan `rupa go dev` (build app.wasm + bridge + static dev server),
#   2. tunggu server siap di port .spec,
#   3. buka halaman di Firefox headless,
#   4. klik tombol rotate/remove/add/reorder dan periksa DOM.
#
# Butuh: bin/rupa, Firefox ESR, libfirefox-marionette-perl.
use strict;
use warnings;
use FindBin;
use File::Spec;
use IO::Socket::INET;
use JSON::PP;
use Firefox::Marionette;

my $root    = File::Spec->rel2abs( File::Spec->catdir( $FindBin::Bin, '..', '..' ) );
my $project = File::Spec->catdir( $FindBin::Bin, 'keyed' );
my $dist    = File::Spec->catdir( $project, 'dist' );
my $port    = 8099;
my $url     = "http://127.0.0.1:$port/";

my ( $server_pid, $fx );
END {
    my $status = $?;
    if ($fx) { eval { $fx->quit(); }; }
    if ($server_pid) { kill 'TERM', $server_pid; waitpid $server_pid, 0; }
    $? = $status;
}

my $fail = 0;
sub ok {
    my ( $cond, $name, $detail ) = @_;
    if ($cond) { print "PASS | $name\n"; }
    else {
        print "FAIL | $name", ( defined $detail ? " ($detail)" : "" ), "\n";
        $fail = 1;
    }
}

sub find_firefox {
    for my $env (qw(RUPA_FIREFOX_BIN FIREFOX_BIN FIREFOX)) {
        my $bin = $ENV{$env};
        return $bin if $bin && -x $bin;
    }
    for my $name (qw(firefox-esr firefox)) {
        for my $dir (split /:/, $ENV{PATH} // '') {
            next unless length $dir;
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
if (!$firefox) {
    print "FAIL | Firefox binary tidak ditemukan (set RUPA_FIREFOX_BIN)\n";
    print "keyed browser: FAIL\n";
    exit 1;
}

# 1. Jalankan dev server Rupa (sekaligus build app.wasm + bridge).
$server_pid = fork();
if ( !defined $server_pid ) { die "fork: $!"; }
if ( !$server_pid ) {
    chdir $project or exit 127;
    exec File::Spec->catfile( $root, 'bin', 'rupa' ), 'go', 'dev';
    exit 127;
}
my $up = 0;
for ( 1 .. 150 ) {
    my $sock = IO::Socket::INET->new(
        PeerAddr => '127.0.0.1', PeerPort => $port, Proto => 'tcp', Timeout => 1 );
    if ($sock) { close $sock; $up = 1; last; }
    select undef, undef, undef, 0.1;
}
ok( $up, 'rupa go dev siap' ) or exit 1;
ok( -f File::Spec->catfile( $dist, 'app.wasm' ), 'build app.wasm' );
ok( -f File::Spec->catfile( $dist, 'rupa-host.js' ), 'build bridge asli' );

# 2. Firefox headless.
$ENV{MOZ_HEADLESS} = 1;
$ENV{MOZ_DISABLE_CONTENT_SANDBOX}          = 1;
$ENV{MOZ_DISABLE_GMP_SANDBOX}              = 1;
$ENV{MOZ_DISABLE_RDD_SANDBOX}              = 1;
$ENV{MOZ_DISABLE_SOCKET_PROCESS_SANDBOX}   = 1;

$fx = Firefox::Marionette->new(
    binary  => $firefox,
    visible => 0,
);
$fx->go($url);

# Tunggu aplikasi Rupa selesai render awal.
my $ready = 0;
for ( 1 .. 100 ) {
    my $count = eval { $fx->script("return document.querySelectorAll('#list li').length") };
    if ( defined $count && $count == 3 ) { $ready = 1; last; }
    select undef, undef, undef, 0.1;
}
my $startup_error = run_js(
    'return JSON.stringify({out: document.querySelector("#out")?.textContent || "", error: document.querySelector("#rupa-error")?.textContent || ""})'
);
ok( $ready, 'app.wasm render 3 item', $startup_error ) or exit 1;

sub run_js {
    my ($code) = @_;
    return eval { $fx->script($code) };
}

# 4a. Simpan referensi node awal + cek urutan.
my $initial = run_js(<<'JS');
window.__refs = {};
var items = document.querySelectorAll('#list li');
for (var i = 0; i < items.length; i++) {
  window.__refs[items[i].getAttribute('data-k')] = items[i];
}
return JSON.stringify({
  keys: Array.prototype.map.call(items, function (el) { return el.getAttribute('data-k'); }),
  order: document.querySelector('#order').textContent
});
JS
my $got = JSON::PP->new->decode( $initial // '{}' );
ok( ( $got->{order} // '' ) eq 'a,b,c', 'urutan awal', $got->{order} );
ok( join( ',', @{ $got->{keys} || [] } ) eq 'a,b,c', 'node awal 3', join( ',', @{ $got->{keys} || [] } ) );

# 4b. Rotate: b,c,a. Node a/b/c harus dipakai ulang (identitas sama).
my $rotate = run_js(<<'JS');
document.querySelector('#rotate').click();
var items = document.querySelectorAll('#list li');
var keys = Array.prototype.map.call(items, function (el) { return el.getAttribute('data-k'); });
var same = items.length === 3 && Array.prototype.every.call(items, function (el) {
  return window.__refs[el.getAttribute('data-k')] === el;
});
return JSON.stringify({ keys: keys, same: same, order: document.querySelector('#order').textContent });
JS
$got = JSON::PP->new->decode( $rotate // '{}' );
ok( join( ',', @{ $got->{keys} || [] } ) eq 'b,c,a', 'rotate: urutan b,c,a', join( ',', @{ $got->{keys} || [] } ) );
ok( $got->{same}, 'rotate: node dipakai ulang' );
ok( ( $got->{order} // '' ) eq 'b,c,a', 'rotate: teks order', $got->{order} );

# 4c. Remove a: b,c. Node b,c tetap; node a lepas dari dokumen.
my $remove = run_js(<<'JS');
document.querySelector('#remove').click();
var items = document.querySelectorAll('#list li');
var keys = Array.prototype.map.call(items, function (el) { return el.getAttribute('data-k'); });
var same = items.length === 2 && Array.prototype.every.call(items, function (el) {
  return window.__refs[el.getAttribute('data-k')] === el;
});
return JSON.stringify({
  keys: keys,
  same: same,
  aGone: window.__refs.a.isConnected === false,
  order: document.querySelector('#order').textContent
});
JS
$got = JSON::PP->new->decode( $remove // '{}' );
ok( join( ',', @{ $got->{keys} || [] } ) eq 'b,c', 'remove: sisa b,c', join( ',', @{ $got->{keys} || [] } ) );
ok( $got->{same}, 'remove: node b,c dipakai ulang' );
ok( $got->{aGone}, 'remove: node a lepas dari DOM' );

# 4d. Add d di tengah: b,d,c. Node baru d; b,c tetap.
my $add = run_js(<<'JS');
document.querySelector('#add').click();
var items = document.querySelectorAll('#list li');
var keys = Array.prototype.map.call(items, function (el) { return el.getAttribute('data-k'); });
var same = items.length === 3 && Array.prototype.every.call(items, function (el) {
  var key = el.getAttribute('data-k');
  return key === 'd' || window.__refs[key] === el;
});
window.__refs.d = document.querySelector('#list li[data-k="d"]');
return JSON.stringify({ keys: keys, same: same, hasD: !!window.__refs.d });
JS
$got = JSON::PP->new->decode( $add // '{}' );
ok( join( ',', @{ $got->{keys} || [] } ) eq 'b,d,c', 'add: sisip d di tengah', join( ',', @{ $got->{keys} || [] } ) );
ok( $got->{same}, 'add: node b,c dipakai ulang' );
ok( $got->{hasD}, 'add: node d dibuat' );

# 4e. Reorder: c,b,d. Semua node lama dipakai ulang, d ikut pindah.
my $reorder = run_js(<<'JS');
document.querySelector('#reorder').click();
var items = document.querySelectorAll('#list li');
var keys = Array.prototype.map.call(items, function (el) { return el.getAttribute('data-k'); });
var same = items.length === 3 && Array.prototype.every.call(items, function (el) {
  return window.__refs[el.getAttribute('data-k')] === el;
});
return JSON.stringify({ keys: keys, same: same, order: document.querySelector('#order').textContent });
JS
$got = JSON::PP->new->decode( $reorder // '{}' );
ok( join( ',', @{ $got->{keys} || [] } ) eq 'c,b,d', 'reorder: urutan c,b,d', join( ',', @{ $got->{keys} || [] } ) );
ok( $got->{same}, 'reorder: semua node dipakai ulang' );

print $fail ? "keyed browser: FAIL\n" : "keyed browser: OK\n";
exit $fail;
