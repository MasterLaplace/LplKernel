// This file is part of the LplKernel project that is under the MIT License.
// Copyright © 2026 by @MasterLaplace. See the LICENSE file.

/**
 * @brief `\_S5`, a method, gives a String where PM1b_CNT's type goes.
 */
DefinitionBlock ("", "DSDT", 2, "LPLTST", "MADEUPML", 0)
{
    Name (TYPS, Package (0x02) { 0x05, "7" })
    Method (\_S5, 0, NotSerialized) { Return (TYPS) }
}
