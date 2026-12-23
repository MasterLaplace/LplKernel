// This file is part of the LplKernel project that is under the MIT License.
// Copyright © 2026 by @MasterLaplace. See the LICENSE file.

/**
 * @brief `\_PTS` divides by zero before its write to port 0x511; `\_S5` gives type 5 for both registers.
 */
DefinitionBlock ("", "DSDT", 2, "LPLTST", "MADEUPML", 0)
{
    OperationRegion (TOLD, SystemIO, 0x0511, 0x01)
    Field (TOLD, ByteAcc, NoLock, Preserve)
    {
        PTSS,   8
    }

    Name (DIVI, Zero)
    Name (\_S5, Package (0x02) { 0x05, 0x05 })
    Method (\_PTS, 1, NotSerialized)
    {
        Local0 = Arg0 / DIVI
        PTSS = Local0
    }
}
