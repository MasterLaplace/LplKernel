// This file is part of the LplKernel project that is under the MIT License.
// Copyright © 2026 by @MasterLaplace. See the LICENSE file.

/**
 * @brief `\_S5` gives type 5 for PM1a_CNT and 7 for PM1b_CNT; `\_TTS` and `\_PTS` write the state they are given to
 *        ports 0x510 and 0x511.
 */
DefinitionBlock ("", "DSDT", 2, "LPLTST", "MADEUPML", 0)
{
    OperationRegion (TOLD, SystemIO, 0x0510, 0x02)
    Field (TOLD, ByteAcc, NoLock, Preserve)
    {
        TTSS,   8,
        PTSS,   8
    }

    Name (\_S5, Package (0x04) { 0x05, 0x07, Zero, Zero })
    Method (\_TTS, 1, NotSerialized) { TTSS = Arg0 }
    Method (\_PTS, 1, NotSerialized) { PTSS = Arg0 }
}
