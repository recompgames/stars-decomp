/* What the files of code segment 8 share: base/services.c, ui/draw.c. Included by these files only. */
#ifndef STARS_BASE_SERVICES_SHARED_H
#define STARS_BASE_SERVICES_SHARED_H

#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "runtime/ctl.h"
#include "runtime/dialog.h"
#include "runtime/kernel.h"
#include "runtime/kernel_file.h"
#include "runtime/mem.h"
#include "src/crt34.h"
#include "src/ui.h"

/* Functions that another file of the segment calls directly. */
uint16_t string_by_number(int16_t number);
void skip_spaces(uint16_t at, uint16_t end);
void drop_last_spaces(uint16_t start, uint16_t end);
void drop_last_word(uint16_t start, uint16_t end);
uint16_t read_far_block(uint16_t file, uint32_t out, uint32_t bytes);


#endif /* STARS_BASE_SERVICES_SHARED_H */
