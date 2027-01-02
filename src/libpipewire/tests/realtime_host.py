#!/usr/bin/env python3
# Host tests for the priorities of an audio stream's loop thread and of the thread that serves it: pipe_client.c on a private PipeWire, in the
# namespaces of a guest (user and PID namespace, the host's /proc), with the system's rtkit where one answers and with
# a stand-in on the private bus for refusals and for counting requests. Needs PipeWire, WirePlumber, python3-gi.
#
# usage: python3 src/libpipewire/tests/realtime_host.py [REPO_ROOT]

import os
import pathlib
import shlex
import socket
import subprocess
import sys
import tempfile

DRIVER = r"""
#include "pipe_client.c"
#include <sys/resource.h>
#include <sys/syscall.h>
#include <sys/wait.h>
static int on_loop(struct spa_loop* l, bool a, uint32_t s, const void* d, size_t n, void* out)
{
	pid_t child = fork();
	if (!child) { printf("child policy %d\n", sched_getscheduler(0)); fflush(stdout); _exit(0); }
	waitpid(child, NULL, 0);
	*(int*) out = sched_getscheduler(0) & ~SCHED_RESET_ON_FORK;
	return 0;
}
static int on_loop_policy(struct spa_loop* l, bool a, uint32_t s, const void* d, size_t n, void* out)
{
	*(int*) out = sched_getscheduler(0) & ~SCHED_RESET_ON_FORK;
	return 0;
}
static long now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static struct darling_pw_stream* open_stream(long* took)
{
	struct darling_pw_stream_config c = { 0 }; struct darling_pw_stream* s = NULL;
	c.media = DARLING_PW_MEDIA_AUDIO; c.name = "CoreAudio"; c.application_name = "realtime-test"; c.rate = 48000; c.channels = 2;
	long start = now_ms();
	if (darling_pw_stream_create(&c, -1, NULL, NULL, &s)) { puts("no stream"); exit(2); }
	if (took) *took = now_ms() - start;
	if (darling_pw_stream_wait(s, 3000) < 0) { puts("no stream"); exit(2); }
	return s;
}
/* The kernel's priority of a thread: 20 for a normal one, negative while realtime or boosted to it. */
static void* watch(void* path)
{
	char line[512] = ""; long priority = 0; int policy = -1;
	usleep(1000000);
	FILE* f = fopen(path, "r");
	if (f && fgets(line, sizeof line, f))
	{
		char* p = strrchr(line, ')') + 2;
		for (int field = 3; p; field++, p = strchr(p, ' '), p = p ? p + 1 : p)
		{
			if (field == 18) priority = atol(p);
			if (field == 41) policy = atoi(p);
		}
	}
	printf("hanging pump priority %ld policy %d\n", priority, policy);
	return NULL;
}
/* As the pump of CoreAudio: the buffer is filled with the loop lock held. The first one takes `hang` ms. */
static int play(struct darling_pw_stream* s, int hang)
{
	char self[64] = "", path[128];
	pthread_t watcher;
	int buffers = 0;
	if (readlink("/proc/thread-self", self, sizeof self - 1) > 0) snprintf(path, sizeof path, "/proc/%s/stat", self);
	for (int i = 0; i < 2000 && buffers < 20; i++)
	{
		struct darling_pw_buffer b; void* cookie;
		darling_pw_stream_wait_event(s, 2);
		darling_pw_stream_lock(s);
		if (darling_pw_stream_dequeue(s, &b, &cookie) > 0)
		{
			if (hang)
			{
				pthread_create(&watcher, NULL, watch, path);
				for (long end = now_ms() + hang; now_ms() < end;) { } /* spins: no sleep, no block */
				hang = 0;
				pthread_join(watcher, NULL);
			}
			memset(b.data, 0, b.capacity);
			darling_pw_stream_queue(s, cookie, b.capacity);
			buffers++;
		}
		darling_pw_stream_unlock(s);
		usleep(2000);
	}
	return buffers;
}
static int own_nice(void) { return getpriority(PRIO_PROCESS, syscall(SYS_gettid)); }
static void* started(void* data) { printf("thread started from it: nice %d\n", own_nice()); return NULL; }
/* As the pump of CoreAudio, then what an IOProc may start from it. */
static void* pump(void* stream)
{
	darling_pw_stream_raise_thread(stream);
	for (int i = 0; i < 100 && own_nice() == 0; i++) usleep(10000);
	printf("pump nice %d\n", own_nice());
	pthread_t t;
	pthread_create(&t, NULL, started, NULL);
	pthread_join(t, NULL);
	pid_t child = fork();
	if (!child) { printf("forked child: nice %d\n", own_nice()); fflush(stdout); _exit(0); }
	waitpid(child, NULL, 0);
	return NULL;
}
/* A stream that stops right after its start. */
static void* brief(void* stream)
{
	darling_pw_stream_raise_thread(stream);
	darling_pw_stream_release_thread(stream);
	return NULL;
}
int main(int argc, char** argv)
{
	setvbuf(stdout, NULL, _IOLBF, 0);
	if (!strcmp(argv[1], "limits"))
	{
		struct rlimit l = { strtoul(argv[2], 0, 0), strtoul(argv[3], 0, 0) };
		if (setrlimit(RLIMIT_RTTIME, &l)) return 2;
		struct darling_pw_stream* s = open_stream(NULL);
		usleep(500000);
		darling_pw_stream_destroy(s);
		getrlimit(RLIMIT_RTTIME, &l);
		printf("rttime %lu %lu\n", (unsigned long) l.rlim_cur, (unsigned long) l.rlim_max);
		return 0;
	}
#ifdef RT_THREADS
	/* A loop whose thread does not run: the request for it is given up, and the next stream still asks. */
	if (!strcmp(argv[1], "late"))
	{
		pw_init(NULL, NULL);
		struct darling_pw_stream late = { .loop = pw_thread_loop_new("late", NULL) };
		make_loop_realtime(&late);
		printf("late loop realtime %d\n", late.realtime);
		struct darling_pw_stream* s = open_stream(NULL);
		usleep(500000);
		darling_pw_stream_destroy(s);
		return 0;
	}
#endif
	if (!strcmp(argv[1], "quick"))
	{
		pthread_t t;
		struct darling_pw_stream* s = open_stream(NULL);
		usleep(300000);
		pthread_create(&t, NULL, brief, s);
		pthread_join(t, NULL);
		darling_pw_stream_destroy(s);
		s = open_stream(NULL);
		usleep(300000);
		pthread_create(&t, NULL, pump, s);
		pthread_join(t, NULL);
		printf("second loop realtime %d\n", s->realtime);
		darling_pw_stream_destroy(s);
		return 0;
	}
	if (!strcmp(argv[1], "churn"))
	{
		/* Streams destroyed right after their creation, then, outside the window of the request limit, one more. */
		for (int i = 0; i < 50; i++)
			darling_pw_stream_destroy(open_stream(NULL));
		sleep(RT_WINDOW_SECONDS + 2);
		struct darling_pw_stream* s = open_stream(NULL);
		for (int i = 0; i < 100 && !s->realtime; i++)
			usleep(10000);
		printf("the long stream: loop realtime %d\n", s->realtime);
		darling_pw_stream_destroy(s);
		return 0;
	}
	if (!strcmp(argv[1], "raise"))
	{
		struct darling_pw_stream* s[3];
		pthread_t t;
		int count = atoi(argv[2]);
		for (int i = 0; i < count; i++)
		{
			s[i] = open_stream(NULL);
			usleep(200000);
			pthread_create(&t, NULL, pump, s[i]);
			pthread_join(t, NULL);
		}
		printf("this thread: nice %d\n", own_nice());
		for (int i = 0; i < count; i++) darling_pw_stream_destroy(s[i]);
		return 0;
	}
	/* As a program that starts input and output together: the second request comes while the first is under way. */
	if (!strcmp(argv[1], "two"))
	{
		struct darling_pw_stream* a = open_stream(NULL);
		struct darling_pw_stream* b = open_stream(NULL);
		usleep(800000);
		darling_pw_stream_destroy(a);
		darling_pw_stream_destroy(b);
		return 0;
	}
	if (!strcmp(argv[1], "many"))
	{
		struct darling_pw_stream* s[3];
		for (int i = 0; i < 3; i++) { s[i] = open_stream(NULL); usleep(100000); }
		usleep(500000);
		int lines = 0;
		FILE* log = fopen(argv[2], "r");
		for (int c; log && (c = fgetc(log)) != EOF;) lines += c == '\n';
		printf("three open, %d requests\n", lines);
		for (int i = 0; i < 3; i++) darling_pw_stream_destroy(s[i]);
		for (int i = 0; i < 6; i++) darling_pw_stream_destroy(open_stream(NULL));
		return 0;
	}
	long took = 0;
	struct darling_pw_stream* s = open_stream(&took);
	if (!strcmp(argv[1], "time"))
	{
		long start = now_ms();
		darling_pw_stream_destroy(s);
		long destroy = now_ms() - start;
		fprintf(stdout, "create %s destroy %s\n", took < 250 ? "prompt" : "slow", destroy < 1500 ? "bounded" : "slow");
		printf("took %ld ms and %ld ms\n", took, destroy);
		return 0;
	}
	int policy = -1;
	/* The request is answered on a thread of its own. */
	for (int i = 0; i < 300; i++)
	{
		pw_loop_invoke(pw_thread_loop_get_loop(s->loop), on_loop_policy, 0, NULL, 0, true, &policy);
		if (policy != 0) break;
		usleep(10000);
	}
	printf("buffers %d\n", play(s, atoi(argv[2])));
	pw_loop_invoke(pw_thread_loop_get_loop(s->loop), on_loop, 0, NULL, 0, true, &policy);
	printf("loop policy %d\n", policy);
	darling_pw_stream_destroy(s);
	return 0;
}
"""


def fake_rtkit(address, log, answer):
    from gi.repository import Gio, GLib
    bus = Gio.DBusConnection.new_for_address_sync(
        address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION,
        None, None)
    node = Gio.DBusNodeInfo.new_for_xml(
        "<node><interface name='org.freedesktop.RealtimeKit1'><method name='MakeThreadRealtimeWithPID'>"
        "<arg type='t' direction='in'/><arg type='t' direction='in'/><arg type='u' direction='in'/>"
        "</method><method name='MakeThreadHighPriorityWithPID'>"
        "<arg type='t' direction='in'/><arg type='t' direction='in'/><arg type='i' direction='in'/>"
        "</method><property name='MinNiceLevel' type='i' access='read'/>"
        "<property name='RTTimeUSecMax' type='x' access='read'/></interface></node>")

    def call(connection, sender, path, interface, method, parameters, invocation):
        high = method == "MakeThreadHighPriorityWithPID"
        with open(log, "a") as out:
            out.write(f"high {parameters[2]}\n" if high else "request\n")
        if answer == "slow":
            GLib.timeout_add(100, lambda: invocation.return_value(None))
        elif answer == "ok" or (answer == "denyhigh" and not high):
            invocation.return_value(None)
        else:
            invocation.return_dbus_error("org.freedesktop.DBus.Error.AccessDenied", "refused by the test")

    # A level of its own, so that a fixed one would show.
    bus.register_object("/org/freedesktop/RealtimeKit1", node.interfaces[0], call,
                        lambda *a: GLib.Variant("x", 200000) if a[4] == "RTTimeUSecMax" else GLib.Variant("i", -7),
                        None)
    Gio.bus_own_name_on_connection(bus, "org.freedesktop.RealtimeKit1", Gio.BusNameOwnerFlags.NONE,
                                   lambda *a: print("ready", flush=True), None)
    GLib.MainLoop().run()


if sys.argv[1:2] == ["--fake-rtkit"]:
    fake_rtkit(*sys.argv[2:5])

root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
source = root / "src/libpipewire"
session = source / "tests/guest/session.sh"
NS = ["unshare", "--user", "--map-root-user", "--pid", "--fork"]
rtkit = subprocess.run(["busctl", "--system", "get-property", "org.freedesktop.RealtimeKit1",
                        "/org/freedesktop/RealtimeKit1", "org.freedesktop.RealtimeKit1", "MaxRealtimePriority"],
                       capture_output=True).returncode == 0
failures = []


def check(ok, what):
    print(f"{'ok  ' if ok else 'FAIL'} {what}")
    if not ok:
        failures.append(what)


with tempfile.TemporaryDirectory(prefix="pwrt-") as tmp:
    tmp = pathlib.Path(tmp)
    (tmp / "driver.c").write_text(DRIVER)
    flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "libpipewire-0.3"], text=True).split()
    subprocess.run(["cc", "-w", "-D_GNU_SOURCE", str(tmp / "driver.c"), str(source / "pipe_volume.c"),
                    str(source / "pipe_audio_info.c"), "-I", str(source), "-I", str(source / "include"), *flags,
                    "-lpthread", "-ldl", "-o", str(tmp / "driver")], check=True)
    (tmp / "nosystemd").mkdir()
    (tmp / "nosystemd/libsystemd.so.0").write_bytes(b"")
    # A bus that takes the connection and never answers.
    silent = socket.socket(socket.AF_UNIX)
    silent.bind(str(tmp / "silent"))
    silent.listen(8)
    # PipeWire's own module-rt would wait for that bus too.
    (tmp / "cfg/pipewire/client.conf.d").mkdir(parents=True)
    (tmp / "cfg/pipewire/client.conf.d/no-rt.conf").write_text("context.properties = { module.rt = false }\n")
    env = {k: v for k, v in os.environ.items() if k not in ("PIPEWIRE_REMOTE", "PIPEWIRE_CONFIG_DIR", "DISPLAY",
                                                           "WAYLAND_DISPLAY", "DBUS_SYSTEM_BUS_ADDRESS")}
    env.update(GVFS_DISABLE_FUSE="1", GIO_USE_VFS="local")
    server = tmp / "s"
    for line in subprocess.check_output(["bash", str(session), "start", str(server), "native"], env=env,
                                        text=True).splitlines():
        env.update(word.split("=", 1) for word in shlex.split(line.removeprefix("export ")) if "=" in word)
    env["PIPEWIRE_RUNTIME_DIR"] = str(server)

    def run(name, args, want, prefix=(), extra={}, logs=0):
        # sh stays PID 1 of a new namespace: a guest's program is not it either.
        command = [*prefix, "sh", "-c", '"$@"; echo "status $?"', "sh", str(tmp / "driver"), *args]
        result = subprocess.run(command, env=env | extra, capture_output=True, text=True, timeout=60)
        lines = result.stdout.splitlines()
        logged = result.stderr.count("priority for audio")
        check(all(w in lines for w in ["status 0", *want]) and logged == logs,
              f"{name}: {'; '.join(lines)}; log lines {logged}")

    played = ["buffers 20"]
    realtime = [*played, "loop policy 2", "child policy 0"]
    normal = [*played, "loop policy 0", "child policy 0"]
    try:
        if rtkit:
            run("realtime in a guest's namespaces", ["play", "0"], realtime, NS)
            run("realtime natively", ["play", "0"], realtime)
            run("an IOProc that hangs for 2 s", ["play", "2000"], [*realtime, "hanging pump priority 20 policy 0"], NS)
        else:
            print("SKIP the cases that need rtkit: none answers")
        run("a /proc of the namespace's own: no request", ["play", "0"], normal, [*NS, "--mount-proc"], logs=1)
        if rtkit:
            level = subprocess.check_output(["busctl", "--system", "get-property", "org.freedesktop.RealtimeKit1",
                "/org/freedesktop/RealtimeKit1", "org.freedesktop.RealtimeKit1", "MinNiceLevel"], text=True).split()[1]
            run("the pump is raised, what it starts is not", ["raise", "1"], [f"pump nice {level}",
                "thread started from it: nice 0", "forked child: nice 0", "this thread: nice 0"], NS)
            run("stopped at once, then a second stream", ["quick"], [f"pump nice {level}", "second loop realtime 1"], NS)
            run("50 streams destroyed at once, then a long one", ["churn"], ["the long stream: loop realtime 1"], NS)
        run("no rtkit for the pump", ["raise", "1"], ["pump nice 0"], NS,
            {"DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/nonexistent"}, logs=1)
        run("invalid bus address", ["play", "0"], normal, NS,
            {"DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/nonexistent"}, logs=1)
        run("a bus that never answers", ["time"], ["create prompt destroy bounded"], NS,
            {"DBUS_SYSTEM_BUS_ADDRESS": f"unix:path={tmp}/silent", "XDG_CONFIG_HOME": str(tmp / "cfg")}, logs=1)
        run("no libsystemd", ["play", "0"], normal, NS, {"LD_LIBRARY_PATH": str(tmp / "nosystemd")}, logs=1)
        if rtkit:
            # The limits of the process are lowered to what rtkit accepts, never raised.
            for soft, hard, after in ((100000, -1, "100000 200000"), (50000, 150000, "50000 150000"),
                                      (-1, -1, "200000 200000")):
                run(f"RTTIME limits {soft} {hard}", ["limits", str(soft), str(hard)], [f"rttime {after}"], NS)
        # Nine streams: two realtime threads alive, four requests in 20 s; after a refusal none.
        for answer, mode, requests, logs in (("ok", "many", 4, 0), ("deny", "many", 1, 1), ("ok", "late", 1, 0),
                                            ("slow", "two", 2, 0)):
            log = tmp / f"{answer}-{mode}.log"
            log.write_text("")
            fake = subprocess.Popen([sys.executable, __file__, "--fake-rtkit", env["DBUS_SESSION_BUS_ADDRESS"],
                                     str(log), answer], stdout=subprocess.PIPE, text=True, env=env)
            try:
                assert fake.stdout.readline() == "ready\n"
                held = 2 if answer == "ok" else 1
                name, args, want = f"nine streams, rtkit says {answer}", ["many", str(log)], [f"three open, {held} requests"]
                if mode == "late":
                    name, args, want = "a loop thread that does not start", ["late"], ["late loop realtime 0"]
                if mode == "two":
                    name, args, want = "two streams at once, rtkit slow to answer", ["two"], []
                run(name, args, want,
                    extra={"DBUS_SYSTEM_BUS_ADDRESS": env["DBUS_SESSION_BUS_ADDRESS"]}, logs=logs)
                count = len(log.read_text().splitlines())
                check(count == requests, f"requests: {count}, expected {requests}")
            finally:
                fake.kill()
                fake.wait()
        # Three streams: the level of the service, two raised threads alive; a refusal is said once.
        # A refused nice level does not end the realtime requests.
        for answer, count, lines, logs in (("ok", 3, ["high -7"] * 2 + ["request"] * 2, 0),
                                           ("denyhigh", 3, ["high -7", "request", "request"], 1),
                                           ("deny", 3, ["high -7", "request"], 1)):
            log = tmp / f"{answer}-raise.log"
            log.write_text("")
            fake = subprocess.Popen([sys.executable, __file__, "--fake-rtkit", env["DBUS_SESSION_BUS_ADDRESS"],
                                     str(log), answer], stdout=subprocess.PIPE, text=True, env=env)
            try:
                assert fake.stdout.readline() == "ready\n"
                run(f"{count} pumps, rtkit says {answer}", ["raise", str(count)], [],
                    extra={"DBUS_SYSTEM_BUS_ADDRESS": env["DBUS_SESSION_BUS_ADDRESS"]}, logs=logs)
                asked = sorted(log.read_text().splitlines())
                check(asked == lines, f"requests: {asked}, expected {lines}")
            finally:
                fake.kill()
                fake.wait()
    finally:
        subprocess.run(["bash", str(session), "stop", str(server)], env=env)

sys.exit(1 if failures else 0)
