// SPDX-License-Identifier: GPL-3.0-only
// dh_window_menu: a guest's menu in the Mac's menu bar, AppKit. The first menu, with Hide and Quit, is the provider's own. The calls below may come from any
// thread and never wait for main. who is a connection's queue (dh_window): it is used only between its first dhs_menu and dhs_menu_gone.
#ifndef DH_WINDOW_MENU_H
#define DH_WINDOW_MENU_H
#include <stdint.h>
#include "darlinghost.h"

typedef void (*dhs_menu_event)(void *who, const dh_event *ev);
void dhs_menu_name(const char *utf8); // the program's name, before the loop runs; NULL: none was given
int32_t dhs_menu(void *who, dhs_menu_event event, const void *body, uint32_t size, uint32_t *serial); // body: checked by dhw_check_menu, copied here
int32_t dhs_menu_answer(void *who, uint32_t asking);
void dhs_menu_gone(void *who);  // after it returns who gets no event any more
void dhs_menu_full(void *who);  // a choice was dropped, as the guest has not taken the earlier ones
#ifdef __OBJC__
#import <AppKit/AppKit.h>
void dhs_menu_start(void); // main, before the loop runs: Quit from the Dock goes the same way as from the menu
// The bar for a checked body: the provider's first menu, which takes in the items of the guest's first title, then the others.
NSMenu *dhs_menu_build(const void *body, uint32_t serial);
#endif
#endif
