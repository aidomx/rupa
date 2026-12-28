#!/usr/bin/env perl
# Browser benchmark for the generated Rupa .rpx renderer and real DOM.
use strict;
use warnings;
$| = 1;
use FindBin;
use File::Spec;
use IO::Socket::INET;
use JSON::PP;
use Firefox::Marionette;

my $root = File::Spec->rel2abs(File::Spec->catdir($FindBin::Bin, '..', '..'));
my $project = File::Spec->catdir($root, 'examples', 'web-reactive', 'benchmark');
my $port = 8082;
my $url = "http://127.0.0.1:$port/";
my ($server_pid, $fx);
my $fail = 0;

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

sub ok {
    my ($condition, $name, $detail) = @_;
    if ($condition) {
        print "PASS | $name\n";
    } else {
        print "FAIL | $name", (defined $detail ? " ($detail)" : ""), "\n";
        $fail = 1;
    }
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
die "FAIL | benchmark server tidak siap\n" unless $up;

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

sub wait_until {
    my ($expression) = @_;
    for (1 .. 100) {
        my $ready = js("return ($expression)");
        return 1 if $ready;
        select undef, undef, undef, 0.1;
    }
    return 0;
}

ok(wait_until('document.querySelector("#app")?.getAttribute("data-rupa-ready") === "true"'),
    'WASM benchmark hydrate siap');

my $created = js(q{
  var started = performance.now();
  document.querySelector('[id="@create"]').click();
  window.__createSyncMs = performance.now() - started;
  window.__createFrameMs = null;
  requestAnimationFrame(function () {
    window.__createFrameMs = performance.now() - started;
  });
  var rows = document.querySelectorAll('[id="@rows"] li');
  return JSON.stringify({
    count: rows.length,
    first: rows[0]?.textContent,
    last: rows[rows.length - 1]?.textContent,
    firstKey: rows[0]?.getAttribute("data-key"),
    renderMs: document.querySelector('[id="@render-ms"]')?.textContent
  });
});
my $got = JSON::PP->new->decode($created // '{}');
ok(($got->{count} // 0) == 10000, 'Create merender 10.000 row ke DOM', $created);
ok(($got->{first} // '') eq 'Row 0' && ($got->{last} // '') eq 'Row 9999',
    'Create menghasilkan teks dan urutan row yang benar', $created);
ok(($got->{firstKey} // '') eq '0', 'Key template masuk ke data-key', $created);
ok(($got->{renderMs} // '') =~ /^\d+(?:\.\d+)? ms$/,
    'Renderer melaporkan waktu browser', $created);
ok(wait_until('window.__createFrameMs !== null'), 'Frame setelah create terukur');
my $create_frame = js('return window.__createFrameMs');
my $create_sync = js('return window.__createSyncMs');
print "BENCH | create: renderer=$got->{renderMs}, sync=$create_sync ms, next-frame=$create_frame ms\n";

js('window.__oldFirst = document.querySelector(\'[id="@rows"] li\');');
my $updated = js(q{
  var started = performance.now();
  document.querySelector('[id="@rerender"]').click();
  window.__updateSyncMs = performance.now() - started;
  window.__updateFrameMs = null;
  requestAnimationFrame(function () {
    window.__updateFrameMs = performance.now() - started;
  });
  var rows = document.querySelectorAll('[id="@rows"] li');
  return JSON.stringify({
    count: rows.length,
    first: rows[0]?.textContent,
    last: rows[rows.length - 1]?.textContent,
    replaced: window.__oldFirst !== rows[0],
    renderMs: document.querySelector('[id="@render-ms"]')?.textContent
  });
});
$got = JSON::PP->new->decode($updated // '{}');
ok(($got->{count} // 0) == 10000, 'Rerender mempertahankan jumlah row', $updated);
ok(($got->{first} // '') eq 'Update 1 0' && ($got->{last} // '') eq 'Update 1 9999',
    'Rerender memakai data terbaru', $updated);
ok($got->{replaced}, 'Rerender saat ini mengganti node (baseline non-keyed)', $updated);
ok(($got->{renderMs} // '') =~ /^\d+(?:\.\d+)? ms$/,
    'Rerender melaporkan waktu browser', $updated);
ok(wait_until('window.__updateFrameMs !== null'), 'Frame setelah rerender terukur');
my $update_frame = js('return window.__updateFrameMs');
my $update_sync = js('return window.__updateSyncMs');
print "BENCH | rerender: renderer=$got->{renderMs}, sync=$update_sync ms, next-frame=$update_frame ms\n";

js('document.querySelector(\'[id="@clear"]\').click();');
my $cleared = js('return document.querySelectorAll(\'[id="@rows"] li\').length');
ok(defined $cleared && $cleared == 0, 'Clear mengosongkan DOM');

print $fail ? "browser benchmark: FAIL\n" : "browser benchmark: OK\n";
exit $fail;
