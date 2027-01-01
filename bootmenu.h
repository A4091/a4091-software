//
// Copyright 2022-2023 Stefan Reinauer
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice,
//    this list of conditions and the following disclaimer.
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//

#ifndef BOOTMENU_H
#define BOOTMENU_H

#include <exec/libraries.h>
#include <exec/lists.h>

/* Shared 68k C ABI. Keep these prefixes stable and append future fields.
 * Each relocated driver owns its label and callback until the chooser runs.
 * open() returns TRUE to go back to the list and FALSE to continue boot.
 */
struct BootMenuController {
    struct Node node; /* ln_Name is the complete human-readable label */
    UWORD size;
    BOOL (*open)(BOOL multiple);
    struct Library *driver;
    /* Table fields, available through the end of address in size. */
    const char *model;
    const char *serial; /* optional */
    ULONG address; /* Zorro board base or onboard controller base */
};

struct BootMenuResource {
    struct Node node;
    void (*run)(struct BootMenuResource *); /* chooserresident.S: LN_SIZE */
    UWORD size;
    UWORD chooser_revision;
    struct List controllers;
    BOOL requested;
};

void boot_menu_choose(struct List *controllers);
void boot_chooser_register(struct BootMenuController *controller, BOOL requested);
void boot_menu_register(struct Library *driver);

#endif
