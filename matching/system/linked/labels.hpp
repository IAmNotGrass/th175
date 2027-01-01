#pragma once
namespace AVS {
namespace System {
// Keep distinct addresses for the empty names and the two index suffixes.
struct Labels {
    alignas(4) char moduleName[7];
    alignas(4) char logFormat[7];
    alignas(4) char noDisplay[27]; // initialName occupies the final byte of this aligned slot.
    char initialName[1];
    alignas(4) char noLoop[20];
    alignas(4) char noEnvironment[27];
    char emptyPrefix[1];
    alignas(4) char allocationFailure[34];
    char emptyName[1];
    alignas(4) char noScript[20];
    alignas(4) char initFailure[31];
    alignas(4) char initialized[13];
    alignas(4) char invalidRef[38];
    alignas(4) char released[10];
    Id service30Id;
    Id loggerId;
    Id allocatorId;
    Id registryId;
    Id environmentId;
    Id squirrelId;
    Id displayId;
    Id gameLoopId;
    Id service44Id;
    Id service2cId;
    alignas(4) char defaultPattern[3];
    alignas(4) char diskSuffix[7];
    alignas(4) char wildcard[2];
    alignas(4) char filePattern[6];
    alignas(4) char indexSuffix[7];
    alignas(4) char appendMode[2];
    Id syncId;
    Id renderId;
    Id systemId;
    alignas(4) char findFileName[18];
    alignas(4) char findNextName[18];
    alignas(4) char findCloseName[19];
    alignas(4) char getFilenameName[21];
    alignas(4) char getFileAttributesName[27];
    alignas(4) char getFileAttributesRawName[30];
    alignas(4) char getTimeName[17];
    alignas(4) char showCursorName[20];
    alignas(4) char enableVsyncName[21];
    alignas(4) char setFullscreenName[23];
    alignas(4) char isFullscreenName[22];
    alignas(4) char sleepName[14];
    alignas(4) char setAppModeName[20];
    alignas(4) char setClientRectName[23];
    alignas(4) char getEnvName[16];
    alignas(4) char getSystemMetricsName[26];
    alignas(4) char touchName[14];
    alignas(4) char getUpdateFpsName[22];
    alignas(4) char getRenderFpsName[22];
    alignas(4) char nextArgs[55];
    alignas(4) char closeArgs[56];
    alignas(4) char filenameArgs[58];
    alignas(4) char findArgs[67];
    alignas(4) char cursorArgs[56];
    alignas(4) char vsyncArgs[57];
    alignas(4) char attributesArgs[69];
    alignas(4) char rawArgs[69];
    alignas(4) char timeArgs[47];
    alignas(4) char metricsArgs[63];
    alignas(4) char isFullscreenArgs[52];
    alignas(4) char fullscreenArgs[57];
    alignas(4) char sleepArgs[53];
    alignas(4) char appModeArgs[62];
    alignas(4) char rectArgs[69];
    alignas(4) char envArgs[52];
    alignas(4) char nextName[7];
    alignas(4) char getName[5];
    alignas(4) char invalidInstance[17];
    alignas(4) char invalidArgs[18];
};
static_assert(sizeof(Labels) == 0x794, "module labels");
extern const Labels labels;
} // namespace System
} // namespace AVS
