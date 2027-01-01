// SPDX-License-Identifier: GPL-3.0-only
// The runtime of a stub library made by stubgen.py. It includes no SDK header: a stub library is built with no header of Apple's or of ours, so it cannot
// disagree with the header set of the library that links it. What it uses from outside: write and abort (libSystem), sel_getName (libobjc).
#ifndef FWSTUB_RT_H
#define FWSTUB_RT_H

typedef unsigned long fw_size_t;
struct objc_class;
extern long write(int, const void *, fw_size_t);
extern void abort(void);
#ifdef __OBJC__
extern const char *sel_getName(SEL);
#endif

#define FW_EXPORT __attribute__((visibility("default"), used))

// Ends the program with one line on stderr: "STUB <library>: <what>", where <what> is built from up to three parts. Never returns, never answers.
__attribute__((noreturn, visibility("hidden"), noinline)) void fw_die(const char *lib, const char *a, const char *b, const char *c, const char *d);

// A function: called with whatever arguments, it says its name.
#define FW_FUNC(lib, name) FW_EXPORT __attribute__((noreturn)) void name(void) { fw_die(lib, #name, "", "", ""); }
// A C string constant holding its own name.
#define FW_STRING(name) FW_EXPORT const char name[] = #name;
// A pointer to a C string holding the name (like const char *const _xpc_error_key_description).
#define FW_CPTR(name) FW_EXPORT const char *const name = #name;
// A constant with a value (like kIOMasterPortDefault, a port number 0): a 32-bit integer.
#define FW_VALUE(name, v) FW_EXPORT const unsigned int name = (unsigned int)(v);
// Data that is not an object: size bytes that hold the name (the rest is zero), for a symbol that is only compared by address or read as bytes.
#define FW_DATA(name, size) FW_EXPORT const char name[(size) > sizeof(#name) ? (size) : sizeof(#name)] = #name;

#ifdef __OBJC__
#define FW_DECL_CLASS(name) extern struct objc_class OBJC_CLASS_$_##name;
// An Objective-C class of that name. It has no superclass: +initialize (which the runtime sends) and nothing else is answered; every other message to
// the class or to an instance ends the program with the class and the selector. A category or a subclass in another library loads as usual.
#define FW_CLASS(lib, name) \
	__attribute__((objc_root_class, visibility("default"))) @interface name { struct objc_class *isa; } @end \
	@implementation name \
	+ (void)initialize {} \
	+ (_Bool)resolveClassMethod:(SEL)s { fw_die(lib, "+", sel_getName(s), " sent to class ", #name); } \
	+ (_Bool)resolveInstanceMethod:(SEL)s { fw_die(lib, "-", sel_getName(s), " sent to an instance of ", #name); } \
	@end

// An Objective-C constant (a pointer to an object, like NSString *NSFooNotification): the pointer leads to an instance of a class of its own name that
// answers nothing; a message to it names the constant.
#define FW_OBJECT(lib, name) \
	FW_DECL_CLASS(FWConst_##name) \
	__attribute__((objc_root_class, visibility("default"))) @interface FWConst_##name { struct objc_class *isa; } @end \
	@implementation FWConst_##name \
	+ (void)initialize {} \
	+ (_Bool)resolveClassMethod:(SEL)s { fw_die(lib, "+", sel_getName(s), " sent to the class of the constant ", #name); } \
	+ (_Bool)resolveInstanceMethod:(SEL)s { fw_die(lib, "-", sel_getName(s), " sent to the constant ", #name); } \
	@end \
	static struct { struct objc_class *isa; } fw_inst_##name = { &OBJC_CLASS_$_FWConst_##name }; \
	FW_EXPORT void *const name = &fw_inst_##name;
#endif
#endif
