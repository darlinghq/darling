#include <LaunchServices/LaunchServices.h>
#include <LaunchServices/LaunchServicesPriv.h>
#include <CarbonCore/MacErrors.h>
#include <unistd.h>
#include <cstring>
#include <string>
#include <memory>
#include <vector>
#include <algorithm>
#include <crt_externs.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <sys/stat.h>
#include <stdio.h>
#include <unicode/unistr.h>
#include <CoreServices/UniChar.h>
#include "LSDeliver.h"
#include "LSLog.h"
#include "LSClassic.h"

using namespace icu;

extern char** environ;

namespace
{
    const std::string g_scXdgOpenPath = "/usr/bin/xdg-open";
    const std::string g_scXdgMimePath = "/usr/bin/xdg-mime";

    std::string launchApp(const std::string &app, const std::vector<std::string> &args, bool async = false)
    {
        std::string buffer;
        char **argv = new char*[args.size()+2];
        int index=0;
        argv[0] = strdup(app.c_str());
        std::for_each(std::begin(args), std::end(args), [&argv,&index](const std::string &arg)
        {
            argv[++index] = strdup(arg.c_str());
        });
        argv[++index] = 0;

        int pipes[2];
        pipe(pipes);

        pid_t newPid = fork();

        if (newPid == 0) {
            if (!async) {
                close(pipes[0]);
                dup2(pipes[1], 1);
                close(pipes[1]);
            }
            // close stdin
            close(0);
            execv(argv[0], reinterpret_cast<char *const*>(argv));
            perror("Unable to launch process");
            exit(20);
        }
        else if( newPid > 0 ) {
			int status;

            close(pipes[1]);
            if (!async) {
                char cBuffer[1024];

                ssize_t n;
                while((n = read(pipes[0], cBuffer,sizeof(cBuffer))) > 0) {
                    buffer.append(cBuffer, n);
                }
                buffer +='\0';
                wait(&status);
            }
        }
        for(std::size_t i = 0;i< args.size()+1;++i){
            free(argv[i]);
        }
        delete[] (argv);

        return buffer;
    }

    std::string mimeForFile(const std::string &url)
    {
        std::vector<std::string> args {"query", "filetype",url};
        std::string out = launchApp(g_scXdgMimePath,args);

        return out;
    }

    std::string getDefaultApplication(std::string mimeType)
    {
        return launchApp(g_scXdgMimePath,std::vector<std::string> {"query","default", mimeType});
    }
}


// in FileManager.cpp
bool FSRefMakePath(const FSRef* ref, std::string& out);

#if !__LP64__
OSStatus LSInit(LSInitializeFlags flags)
{
	// Launch Services opens its connections on demand. 10.14.4 returns unimpErr for kLSInitializeDefaults
	// and for LSTerm (noErr for other flags); the documented behaviour of earlier systems is followed.
	return noErr;
}

OSStatus LSTerm(void)
{
	// There are no resources allocated by LSInit to release.
	return noErr;
}
#endif

static
int execvpe(const char* name, char** argv, char** envp)
{
	if (!envp)
		return execvp(name, argv);

	char** orig_env;
	int ret;

	orig_env = environ;
	environ = envp;

	ret = execvp(name, argv);

	environ = orig_env;
	return ret;
}

static OSStatus resolveApplicationExecutable(std::string& exePath)
{
	struct stat info;
	if (stat(exePath.c_str(), &info) != 0)
		return makeOSStatus(errno);
	if (!S_ISDIR(info.st_mode))
		return noErr;

	// Application FSRefs may identify bundle directories, not executable files.
	// Let CoreFoundation handle executable names and supported bundle layouts.
	CFURLRef bundleURL = CFURLCreateFromFileSystemRepresentation(
		kCFAllocatorDefault, (const UInt8*) exePath.c_str(), exePath.size(), true);
	CFBundleRef bundle = bundleURL ? CFBundleCreate(kCFAllocatorDefault, bundleURL) : nullptr;
	CFURLRef executableURL = bundle ? CFBundleCopyExecutableURL(bundle) : nullptr;
	UInt8 path[PATH_MAX];
	Boolean gotPath = executableURL && CFURLGetFileSystemRepresentation(
		executableURL, true, path, sizeof(path));
	if (executableURL)
		CFRelease(executableURL);
	if (bundle)
		CFRelease(bundle);
	if (bundleURL)
		CFRelease(bundleURL);
	if (!gotPath)
		return kLSNoExecutableErr;

	exePath = (const char*) path;
	return noErr;
}

static bool copyUTF8String(CFTypeRef value, std::string& out)
{
	if (!value || CFGetTypeID(value) != CFStringGetTypeID())
		return false;

	CFStringRef string = (CFStringRef) value;
	CFIndex capacity = CFStringGetMaximumSizeForEncoding(CFStringGetLength(string), kCFStringEncodingUTF8) + 1;
	if (capacity <= 0)
		return false;

	std::vector<char> buffer(capacity);
	if (!CFStringGetCString(string, buffer.data(), buffer.size(), kCFStringEncodingUTF8))
		return false;
	out = buffer.data();
	return true;
}

// The environment of the new process: the caller's, with the requested variables set on top of it.
// The documentation describes the dictionary as the variables to set in the launched process; it does
// not say what the rest of the environment is. macOS 10.14.4 and 26.7.3 keep the caller's variables
// and replace the ones the dictionary names (black-box observation).
//
// QUIRK: an entry whose name or value is not a string is skipped and the application is launched; an
// empty name is a paramErr; a name that contains '=' is passed on as it is. Not documented. Evidence:
// black-box observation on macOS 10.14.4 (tier 2). macOS 26.7.3 differs (kLSUnknownErr for an entry
// that is not a string, an empty name skipped); the older behaviour is followed.
// Test: tests/launchservices-open-application.c, tests/launchservices-environment.rb
static OSStatus mergeEnvironment(CFDictionaryRef requested, std::vector<std::string>& merged)
{
	// a library reads the process environment through _NSGetEnviron(), not the environ variable
	for (char** entry = *_NSGetEnviron(); entry && *entry; entry++)
		merged.emplace_back(*entry);

	CFIndex count = CFDictionaryGetCount(requested);
	std::vector<const void*> keys(count), values(count);
	CFDictionaryGetKeysAndValues(requested, keys.data(), values.data());

	for (CFIndex i = 0; i < count; i++)
	{
		std::string key, value;
		if (!copyUTF8String((CFTypeRef) keys[i], key) || !copyUTF8String((CFTypeRef) values[i], value))
			continue;
		if (key.empty())
			return paramErr;

		std::string prefix = key + "=";
		auto existing = std::find_if(merged.begin(), merged.end(), [&](const std::string& e) {
			return e.compare(0, prefix.size(), prefix) == 0;
		});
		if (existing != merged.end())
			*existing = prefix + value;
		else
			merged.push_back(prefix + value);
	}
	return noErr;
}

// Starts the program at exePath in a process of its own and reports the process (the tail of LSOpenApplication, shared with the classic launch).
static OSStatus spawnProcess(const std::string& exePath, std::vector<char*>& argv, std::vector<char*>& envp,
	const AppleEvent* initialEvent, ProcessSerialNumber* outPSN)
{
	int pipefds[2];
	pid_t pid;
	OSStatus rv = noErr;

	// https://stackoverflow.com/questions/1584956/how-to-handle-execvp-errors-after-fork
	
	if (pipe(pipefds))
		return makeOSStatus(errno);

	fcntl(pipefds[1], F_SETFD, fcntl(pipefds[1], F_GETFD) | FD_CLOEXEC);

	switch (pid = fork())
	{
		case -1:
			rv = makeOSStatus(errno);
			break;
		case 0:
			close(pipefds[0]);
			// QUIRK: the launched application is not in the caller's session and leads a process group of
			// its own. Not documented. Evidence: black-box observation on macOS 10.14.4 and 26.7.3
			// (tier 2): an application started with LSOpenApplication has launchd as its parent, is in
			// launchd's session and leads its own process group. This path has no launchd parent, so the
			// new process starts a session of its own, which gives the same two properties.
			// Test: tests/launchservices-open-application.c, tests/launchservices-process-output.rb
			if (setsid() == -1)
			{
				write(pipefds[1], &errno, sizeof(int));
				_exit(1);
			}
			execvpe(exePath.c_str(), &argv[0], envp.empty() ? nullptr : envp.data());
			write(pipefds[1], &errno, sizeof(int));
			_exit(1);
			break;
		default:
		{
			int err, count;
			close(pipefds[1]);

			while ((count = read(pipefds[0], &err, sizeof(errno))) == -1)
			{
				if (errno != EAGAIN && errno != EINTR)
					break;
			}

			if (count == sizeof(err))
				rv = makeOSStatus(err);
			else if (count < 0)
				rv = makeOSStatus(errno);
			else if (count != 0)
				rv = makeOSStatus(EIO);
			else
			{
				// The initial event is the new process's first event.
				if (initialEvent)
				{
					OSStatus delivered = _LSDeliverEvent(initialEvent, pid, true);
					if (delivered != noErr)
						LS_LOG_ERROR("LaunchServices: could not deliver the initial event to process %d: %d",
							(int) pid, (int) delivered);
				}
				if (outPSN)
				{
					// Match HIServices GetProcessForPID, but do not publish a
					// process identifier when the launch error pipe reports failure.
					outPSN->highLongOfPSN = 0;
					outPSN->lowLongOfPSN = pid;
				}
			}
			close(pipefds[0]);
		}
	}
	
	return rv;
}

OSStatus LSOpenApplication(const LSApplicationParameters *appParams, ProcessSerialNumber *outPSN)
{
	if (!appParams || !appParams->application)
		return paramErr;

	std::string exePath, bundlePath;
	std::vector<std::string> argumentStorage;
	std::vector<char*> argv;
	std::vector<std::string> environmentStorage;
	std::vector<char*> envp;
	OSStatus rv = noErr;

	if (!FSRefMakePath(appParams->application, exePath))
		return fnfErr;
	bundlePath = exePath;
	rv = resolveApplicationExecutable(exePath);
	if (rv != noErr)
		return rv;

	// A running instance of the application gets the initial event (or, without one, a reopen) instead of a launch.
	if (!(appParams->flags & kLSLaunchNewInstance) && bundlePath != exePath)
	{
		CFURLRef bundleURL = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault,
			(const UInt8*) bundlePath.c_str(), bundlePath.size(), true);
		pid_t running = bundleURL ? _LSFindRunningApplication(bundleURL) : 0;
		if (bundleURL)
			CFRelease(bundleURL);
		if (running > 0)
		{
			rv = appParams->initialEvent ? _LSDeliverEvent(appParams->initialEvent, running, false)
				: _LSDeliverReopenEvent(running);
			if (rv == noErr && outPSN)
			{
				outPSN->highLongOfPSN = 0;
				outPSN->lowLongOfPSN = running;
			}
			return rv;
		}
	}

	if (appParams->argv != nullptr)
	{
		CFIndex count = CFArrayGetCount(appParams->argv);

		for (CFIndex i = 0; i < count; i++)
		{
			CFStringRef ref = (CFStringRef) CFArrayGetValueAtIndex(appParams->argv, i);
			if (CFGetTypeID(ref) != CFStringGetTypeID())
				return paramErr;

			CFIndex capacity = CFStringGetMaximumSizeForEncoding(
				CFStringGetLength(ref), kCFStringEncodingUTF8) + 1;
			if (capacity <= 0)
				return paramErr;
			std::vector<char> buffer(capacity);
			if (!CFStringGetCString(ref, buffer.data(), buffer.size(), kCFStringEncodingUTF8))
				return paramErr;
			argumentStorage.emplace_back(buffer.data());
		}
		// Take pointers only after storage growth can no longer invalidate them.
		for (std::string& argument : argumentStorage)
			argv.push_back((char*) argument.c_str());
		argv.push_back(nullptr);
	}
	else
	{
		argv.push_back((char*) exePath.c_str());
		argv.push_back(nullptr);
	}

	if (appParams->environment != nullptr)
	{
		rv = mergeEnvironment(appParams->environment, environmentStorage);
		if (rv != noErr)
			return rv;
		for (std::string& entry : environmentStorage)
			envp.push_back((char*) entry.c_str());
		envp.push_back(nullptr);
	}

	return spawnProcess(exePath, argv, envp, appParams->initialEvent, outPSN);
}

// The program of a file that has classic code (CODE resources, a cfrg resource or a PEF container), started with the classic launcher whatever the
// Finder type of the file is: the Process Manager's LaunchApplication runs the code of the file it is given (a launcher that starts the data file of
// its own game is the use), where LSOpenApplication takes applications only (Finder type 'APPL'). kLSNoExecutableErr for a file with no classic code.
OSStatus _LSOpenClassicProgram(const FSRef* file, ProcessSerialNumber* outPSN)
{
	std::string path;

	if (!file)
		return paramErr;
	if (!FSRefMakePath(file, path))
		return fnfErr;
	CFURLRef url = CFURLCreateFromFileSystemRepresentation(kCFAllocatorDefault, (const UInt8*) path.c_str(), path.size(), false);
	Boolean classic = url && _LSIsClassicProgramURL(url);
	if (url)
		CFRelease(url);
	if (!classic)
		return kLSNoExecutableErr;

	std::string launcher = LS_CLASSIC_LAUNCHER;
	std::vector<char*> argv = { (char*) launcher.c_str(), (char*) path.c_str(), nullptr };
	std::vector<char*> envp;
	// no environment is passed on explicitly: the new process gets the caller's, as LSOpenApplication gives it
	for (char** entry = *_NSGetEnviron(); entry && *entry; entry++)
		envp.push_back(*entry);
	envp.push_back(nullptr);
	return spawnProcess(launcher, argv, envp, nullptr, outPSN);
}

/*OSStatus LSOpenCFURLRef(CFURLRef inURL, CFURLRef *outLaunchedURL)
{
	// TODO: use 'xdg-mime query' and 'xdg-mime default' to determine the app?

    const char *str = CFStringGetCStringPtr(CFURLGetString(inURL),CFStringGetSystemEncoding());
    std::vector<std::string> args;
    args.push_back(str);
    launchApp(g_scXdgOpenPath,args);
    outLaunchedURL = nullptr;
	return unimpErr;
}*/

OSStatus LSGetExtensionInfo(UniCharCount inNameLen, const UniChar* inNameBuffer, UniCharCount *outExtStartIndex)
{
	if (!outExtStartIndex)
		return paramErr;

	UnicodeString str((const char*) inNameBuffer, inNameLen*2, UNICHAR_ENCODING);
	int32_t pos = str.lastIndexOf('.');

	if (pos == -1)
		*outExtStartIndex = inNameLen;
	else
		*outExtStartIndex = pos;

	return noErr;
}

// TODO: See https://gist.github.com/zorgiepoo/d751cba19a0167a589a2

/*
OSStatus _LSOpenURLsWithRole(CFArrayRef inURLs, LSRolesMask inRole, void *unknown)
{
	CFURLRef url = CFArrayGetValueAtIndex(inURLs, 0);
	LSOpenCFURLRef(url, NULL);
	return noErr;
}
*/

CFStringRef LSUserApplicationType = CFSTR("User");
CFStringRef LSSystemApplicationType = CFSTR("System");
CFStringRef LSInternalApplicationType = CFSTR("Internal");
CFStringRef LSPlugInKitType = CFSTR("PluginKitPlugin");
CFStringRef LSVPNPluginType = CFSTR("VPNPlugin");
