// This file is part of the LplKernel project that is under the MIT License.
// Copyright © 2026 by @MasterLaplace. See the LICENSE file.

/**
 * @brief A platform without `\_S5`, whose `\_PTS` writes the state it is given to port 0x511.
 */
DefinitionBlock ("", "DSDT", 2, "LPLTST", "MADEUPML", 0)
{
    OperationRegion (TOLD, SystemIO, 0x0511, 0x01)
    Field (TOLD, ByteAcc, NoLock, Preserve)
    {
        PTSS,   8
    }

    Method (\_PTS, 1, NotSerialized) { PTSS = Arg0 }
}
