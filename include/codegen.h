#pragma once

#include <stdio.h>

#include "parserhelper.h"

/*
 * Writes ARM64 assembly for a parsed program to out.
 * Returns 0 on success, or -1 (with a message on stderr) if the tree
 * contains something the backend cannot compile.
 */
int generate_assembly(ASTNode program, FILE *out);
