#pragma once
struct Labels {
    alignas(4) char allocationFailure[33];
    alignas(4) char missingSquirrel[29];
    alignas(4) char initializeFailure[19];
    alignas(4) char initialized[12];
    alignas(4) char invalidRefCount[37];
    alignas(4) char released[9];
    Id loggerId;
    Id allocatorId;
    Id registryId;
    Id squirrelId;
    Id regexId;
    alignas(4) char matchName[13];
    alignas(4) char searchName[14];
    alignas(4) char matchError[63];
    alignas(4) char searchError[63];
};
extern const Labels labels;
