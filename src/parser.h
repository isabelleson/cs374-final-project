#ifndef MUSIC_PARSER_H
#define MUSIC_PARSER_H

#include <stdio.h>
#include "ir.h"

extern int lexer_quiet;

/* Parse and semantically validate a music sheet from `in` (or stdin if NULL).
 * Initializes and populates `out_sheet` (caller owns sheet_free()).
 * Returns 0 on success, non-zero on syntax or semantic error. */
int parse_music_sheet(FILE *in, MusicSheet *out_sheet);

#endif /* MUSIC_PARSER_H */
