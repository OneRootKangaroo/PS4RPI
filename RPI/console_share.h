#pragma once

#include <stdbool.h>
#include "sandbird.h"

struct console_share {
    const char *root;
    const char *patch_root;
    const char *dlc_root;
    const char *allowlist;
    int (*power)(bool restart);
};

/* A null share uses the console's default paths. */
bool console_share_handle(sb_Event *event, const struct console_share *share, int *result);

/* Send an already validated package descriptor with the same HEAD/Range support
   used by the installed-package sharing routes. Takes ownership of fd. */
int console_share_send_fd(sb_Stream *stream, int fd, const char *filename, bool head);
