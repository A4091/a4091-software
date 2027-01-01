#include "port.h"
#include "bootmenu.h"
#include <exec/resident.h>
#include <clib/alib_protos.h>
#include <stddef.h>

extern const struct Resident boot_chooser_resident;
_Static_assert(offsetof(struct BootMenuResource, run) == sizeof(struct Node),
               "chooserresident.S calls the function immediately after the node");

/* The first ROM supplies storage for the lifetime of this boot. ROM driver
 * segments stay allocated even after Expunge (their returned SegList is 0).
 */
static struct BootMenuResource initial;
static ULONG extension[3];

static BOOL install_chooser(void)
{
    const ULONG link = 1UL << 31;
    ULONG *slot = SysBase->ResModules;

    if (FindResident(boot_chooser_resident.rt_Name))
        return TRUE; /* Already in the custom Kickstart. */

    const struct Resident *romboot = FindResident("romboot");
    BOOL after_romboot = FALSE;

    /* InitCode holds a cursor into the live array. Link into its unread
     * tail after romboot (-40), preserving the displaced tag and the rest
     * of its array. Ignore modules prepended before romboot by other
     * drivers. InitCode has already passed that part of the list.
     */
    while (slot && *slot) {
        if (*slot & link) {
            slot = (ULONG *)(*slot & ~link);
            continue;
        }
        const struct Resident *tag = (const struct Resident *)*slot;
        if (tag == romboot)
            after_romboot = TRUE;
        if (after_romboot && (tag->rt_Flags & RTF_COLDSTART) &&
            tag->rt_Pri < boot_chooser_resident.rt_Pri) {
            if (!TypeOfMem(slot))
                return FALSE;
            extension[0] = (ULONG)&boot_chooser_resident;
            extension[1] = *slot;
            extension[2] = (ULONG)(slot + 1) | link;
            *slot = (ULONG)extension | link;
            return TRUE;
        }
        slot++;
    }
    return FALSE;
}

static void run_menu(struct BootMenuResource *resource)
{
    struct BootMenuController *controller;

    /* A second InitResident, or a late registration, must not reopen setup. */
    resource->run = NULL;
    if (resource->requested)
        boot_menu_choose(&resource->controllers);

    while ((controller = (struct BootMenuController *)
                         RemHead(&resource->controllers)) != NULL)
        controller->driver->lib_OpenCnt--;
}

void boot_chooser_register(struct BootMenuController *controller, BOOL requested)
{
    /* Increment independently of the driver version when the chooser changes. */
    static const UWORD chooser_revision = 3;
    struct BootMenuResource *resource;

    Forbid();
    resource = OpenResource(boot_chooser_resident.rt_Name);
    if (!resource && install_chooser()) {
        resource = &initial;
        resource->node.ln_Type = NT_RESOURCE;
        resource->node.ln_Name = boot_chooser_resident.rt_Name;
        resource->size = sizeof(*resource);
        resource->run = run_menu;
        NewList(&resource->controllers);
        AddResource(resource);
    }
    if (resource && resource->run) {
        if (chooser_revision > resource->chooser_revision) {
            resource->chooser_revision = chooser_revision;
            resource->run = run_menu;
        }
        resource->requested |= requested;
        controller->driver->lib_OpenCnt++; /* Keep its board state until -45. */
        AddTail(&resource->controllers, &controller->node);
    }
    Permit();
}
