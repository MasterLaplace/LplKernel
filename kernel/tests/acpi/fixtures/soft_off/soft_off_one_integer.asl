// This file is part of the LplKernel project that is under the MIT License.
// Copyright © 2026 by @MasterLaplace. See the LICENSE file.

/**
 * @brief `\_S5` gives both types in one Integer, 5 in its low byte and 7 in the next; no `\_TTS`, no `\_PTS`.
 */
DefinitionBlock ("", "DSDT", 2, "LPLTST", "MADEUPML", 0)
{
    Name (\_S5, Package (0x01) { 0x0705 })
}
