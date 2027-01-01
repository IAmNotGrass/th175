#pragma once

// Fixed offsets relative to the first string (0x2281c). String assignments use the
// explicit character counts because the arrays now live in a shared aggregate.
// The 880-byte shader is missing. This zero-filled diagnostic field cannot pass
// the full read-only data comparison. No shader bytes are taken from a PE.

struct PLangStrings {
    alignas(4) char unknownException[18];
    alignas(4) char badAllocation[15];
    alignas(4) char moduleName[6];
    alignas(4) char messageFormat[7];
    alignas(4) char profile[7];
    char lineBlank[1];
    alignas(4) char shaderEntry[3];
    char lineBlankB[1];
    alignas(4) char missing[29];
    char blankA[1];
    alignas(2) char blankB[1];
    char blankC[1];
    alignas(4) char failure[19];
    alignas(4) char initialized[12];
    alignas(4) char released[9];
    alignas(2) char blankMessageA[1];
    char blankMessageB[1];
    Id loggerId;
    Id squirrelId;
    Id allocatorId;
    Id service1Id;
    Id scriptId;
    Id service3Id;
    Id extraId;
    Id service2Id;
    Id service4Id;
    alignas(4) unsigned char shaderData[880];
    alignas(4) char keyDefineObject[13];
    char compileEmpty[1];
    alignas(2) char gotoArg0[1];
    char gotoArg1[1];
    alignas(4) char keyObject[7];
    char gotoArg2[1];
    alignas(4) char keyNewObject[10];
    alignas(2) char gosubArg0[1];
    char gosubArg1[1];
    alignas(4) char trueDefine[5];
    char gosubArg2[1];
    alignas(2) char waitArg0[1];
    char waitArg1[1];
    alignas(4) char keyImageFile[10];
    alignas(2) char waitArg2[1];
    char waitArg3[1];
    alignas(4) char keyLoadImage[10];
    alignas(2) char balloonEmpty[1];
    alignas(4) char keySetImage[11]; // trailing padding before emptyPath
    char emptyPath[1];
    alignas(4) char keyDefineImage[12];
    alignas(4) char keySetDefaultBalloon[19]; // trailing padding before emptyArg0
    char emptyArg0[1];
    alignas(4) char keyDefaultBalloon[15];
    alignas(4) char keyMove[5];
    alignas(4) char keySetPosition[12];
    alignas(4) char keyMoveImage[10];
    alignas(4) char keySetFocus[9];
    alignas(4) char keyWaitInput[10];
    alignas(4) char keyShow[5];
    alignas(4) char keyHide[5];
    alignas(4) char keySelectBalloon[14];
    alignas(4) char keyClearBalloon[13];
    alignas(4) char keyBlankLineSkip[14];
    alignas(4) char trueBlank[5];
    alignas(4) char keyFontFace[9];
    alignas(4) char keyFontSize[9];
    alignas(4) char keyFontWeight[11];
    alignas(4) char keyRubyFontFace[13];
    alignas(4) char keyRubyFontSize[13];
    alignas(4) char keyTextColor[10];
    alignas(4) char keyBalloon[8];
    alignas(4) char keyBalloonColor[13];
    alignas(4) char keyFontSpacing[12];
    alignas(4) char keySetLocale[10];
    alignas(4) char keyEnableSub[10];
    alignas(4) char trueSub[5];
    alignas(4) char keyAlias[6];
    alignas(4) char keySetFocusOffset[15];
    alignas(4) char keySetFocusBrightness[19];
    alignas(4) char keyEnableFocusStyle[17];
    alignas(4) char trueFocus[5];
    alignas(4) char lineWait[2];
    alignas(4) char lineClear[3];
    alignas(4) char waitMarker[2];
    alignas(4) char clearMarker[3];
    alignas(4) char defaultNameA[14];
    alignas(4) char defaultNameB[14];
    alignas(4) char defaultColor[6];
    alignas(4) char defaultLanguage[3];
    alignas(4) char fontDefaultA[14];
    alignas(4) char fontDefaultB[14];
    alignas(4) char variantSuffix[3];
    alignas(4) char gotoCommand[5];
    alignas(4) char gosubCommand[6];
    alignas(4) char waitCommand[10];
    alignas(4) char balloonDynamic[21];
    alignas(4) char balloonStatic[20];
    alignas(4) char localeNumberFormat[6];
    alignas(4) char localePrefix[8];
    alignas(4) char localeSeparator[2];
    alignas(4) char localeSuffix[5];
    alignas(4) char localeOpenFailure[19];
    Id textureId;
    Id vmQueryId;
    Id localeReaderId;
    alignas(4) char createVMName[16];
    alignas(4) char loadStringTableName[24];
    alignas(4) char getStringLiteralName[25];
    alignas(4) char setPixelShaderName[23];
    alignas(4) char nameVMSTATE_ERROR[20];
    alignas(4) char nameVMSTATE_RUNNING[22];
    alignas(4) char nameVMSTATE_DEAD[19];
    alignas(4) char nameVMSTATE_SUSPEND[22];
    alignas(4) char nameEVENT_USERINPUT[22];
    alignas(4) char nameSTAGE_BALLOON[20];
    alignas(4) char createVmArgs[57];
    alignas(4) char loadArgs[70];
    alignas(4) char loadInstance[17];
    alignas(4) char literalInstance[17];
    alignas(4) char literalArgs[65];
    alignas(4) char invalidStage[40];
    alignas(4) char interactiveName[12];
    alignas(4) char shaderArgs[78];
    alignas(4) char getStateName[9];
    alignas(4) char setEventName[9];
    alignas(4) char getEventName[9];
    alignas(4) char resetEventName[11];
    alignas(4) char setPositionName[12];
    alignas(4) char goToName[5];
    alignas(4) char goSubName[6];
    alignas(4) char focusName[6];
    alignas(4) char messageName[8];
    alignas(4) char clearBalloonName[14];
    alignas(4) char waitInputName[11];
    alignas(4) char setValueName[4];
    alignas(4) char execName[5];
    alignas(4) char getSubName[7];
    alignas(4) char getRoutineNameName[15];
    alignas(4) char invalidInteractive[17];
    alignas(4) char nullVm[11];
    alignas(4) char invalidState[17];
    alignas(4) char invalidSetEvent[17];
    alignas(4) char invalidGetEvent[17];
    alignas(4) char invalidResetEvent[17];
    alignas(4) char invalidPosition[17];
    alignas(4) char invalidGoto[17];
    alignas(4) char invalidGosub[17];
    alignas(4) char focusInvalid[17];
    alignas(4) char messageInvalid[17];
    alignas(4) char clearInvalid[17];
    alignas(4) char invalidWait[17];
    alignas(4) char invalidInstanceSet[17];
    alignas(4) char setCommand[4];
    alignas(4) char invalidArguments[18];
    alignas(4) char invalidExec[17];
    alignas(4) char executeFailed[23];
    alignas(4) char invalidInstanceSub[17];
    alignas(4) char invalidInstanceName[17];
};

static_assert(sizeof(PLangStrings) == 0xbdc, "string block");
static_assert(__builtin_offsetof(PLangStrings, unknownException) == 0x0, "offset of unknownException");
static_assert(__builtin_offsetof(PLangStrings, badAllocation) == 0x14, "offset of badAllocation");
static_assert(__builtin_offsetof(PLangStrings, moduleName) == 0x24, "offset of moduleName");
static_assert(__builtin_offsetof(PLangStrings, messageFormat) == 0x2c, "offset of messageFormat");
static_assert(__builtin_offsetof(PLangStrings, profile) == 0x34, "offset of profile");
static_assert(__builtin_offsetof(PLangStrings, lineBlank) == 0x3b, "offset of lineBlank");
static_assert(__builtin_offsetof(PLangStrings, shaderEntry) == 0x3c, "offset of shaderEntry");
static_assert(__builtin_offsetof(PLangStrings, lineBlankB) == 0x3f, "offset of lineBlankB");
static_assert(__builtin_offsetof(PLangStrings, missing) == 0x40, "offset of missing");
static_assert(__builtin_offsetof(PLangStrings, blankA) == 0x5d, "offset of blankA");
static_assert(__builtin_offsetof(PLangStrings, blankB) == 0x5e, "offset of blankB");
static_assert(__builtin_offsetof(PLangStrings, blankC) == 0x5f, "offset of blankC");
static_assert(__builtin_offsetof(PLangStrings, failure) == 0x60, "offset of failure");
static_assert(__builtin_offsetof(PLangStrings, initialized) == 0x74, "offset of initialized");
static_assert(__builtin_offsetof(PLangStrings, released) == 0x80, "offset of released");
static_assert(__builtin_offsetof(PLangStrings, blankMessageA) == 0x8a, "offset of blankMessageA");
static_assert(__builtin_offsetof(PLangStrings, blankMessageB) == 0x8b, "offset of blankMessageB");
static_assert(__builtin_offsetof(PLangStrings, loggerId) == 0x8c, "offset of loggerId");
static_assert(__builtin_offsetof(PLangStrings, squirrelId) == 0x9c, "offset of squirrelId");
static_assert(__builtin_offsetof(PLangStrings, allocatorId) == 0xac, "offset of allocatorId");
static_assert(__builtin_offsetof(PLangStrings, service1Id) == 0xbc, "offset of service1Id");
static_assert(__builtin_offsetof(PLangStrings, scriptId) == 0xcc, "offset of scriptId");
static_assert(__builtin_offsetof(PLangStrings, service3Id) == 0xdc, "offset of service3Id");
static_assert(__builtin_offsetof(PLangStrings, extraId) == 0xec, "offset of extraId");
static_assert(__builtin_offsetof(PLangStrings, service2Id) == 0xfc, "offset of service2Id");
static_assert(__builtin_offsetof(PLangStrings, service4Id) == 0x10c, "offset of service4Id");
static_assert(__builtin_offsetof(PLangStrings, shaderData) == 0x11c, "offset of shaderData");
static_assert(__builtin_offsetof(PLangStrings, keyDefineObject) == 0x48c, "offset of keyDefineObject");
static_assert(__builtin_offsetof(PLangStrings, compileEmpty) == 0x499, "offset of compileEmpty");
static_assert(__builtin_offsetof(PLangStrings, gotoArg0) == 0x49a, "offset of gotoArg0");
static_assert(__builtin_offsetof(PLangStrings, gotoArg1) == 0x49b, "offset of gotoArg1");
static_assert(__builtin_offsetof(PLangStrings, keyObject) == 0x49c, "offset of keyObject");
static_assert(__builtin_offsetof(PLangStrings, gotoArg2) == 0x4a3, "offset of gotoArg2");
static_assert(__builtin_offsetof(PLangStrings, keyNewObject) == 0x4a4, "offset of keyNewObject");
static_assert(__builtin_offsetof(PLangStrings, gosubArg0) == 0x4ae, "offset of gosubArg0");
static_assert(__builtin_offsetof(PLangStrings, gosubArg1) == 0x4af, "offset of gosubArg1");
static_assert(__builtin_offsetof(PLangStrings, trueDefine) == 0x4b0, "offset of trueDefine");
static_assert(__builtin_offsetof(PLangStrings, gosubArg2) == 0x4b5, "offset of gosubArg2");
static_assert(__builtin_offsetof(PLangStrings, waitArg0) == 0x4b6, "offset of waitArg0");
static_assert(__builtin_offsetof(PLangStrings, waitArg1) == 0x4b7, "offset of waitArg1");
static_assert(__builtin_offsetof(PLangStrings, keyImageFile) == 0x4b8, "offset of keyImageFile");
static_assert(__builtin_offsetof(PLangStrings, waitArg2) == 0x4c2, "offset of waitArg2");
static_assert(__builtin_offsetof(PLangStrings, waitArg3) == 0x4c3, "offset of waitArg3");
static_assert(__builtin_offsetof(PLangStrings, keyLoadImage) == 0x4c4, "offset of keyLoadImage");
static_assert(__builtin_offsetof(PLangStrings, balloonEmpty) == 0x4ce, "offset of balloonEmpty");
static_assert(__builtin_offsetof(PLangStrings, keySetImage) == 0x4d0, "offset of keySetImage");
static_assert(__builtin_offsetof(PLangStrings, emptyPath) == 0x4db, "offset of emptyPath");
static_assert(__builtin_offsetof(PLangStrings, keyDefineImage) == 0x4dc, "offset of keyDefineImage");
static_assert(__builtin_offsetof(PLangStrings, keySetDefaultBalloon) == 0x4e8, "offset of keySetDefaultBalloon");
static_assert(__builtin_offsetof(PLangStrings, emptyArg0) == 0x4fb, "offset of emptyArg0");
static_assert(__builtin_offsetof(PLangStrings, keyDefaultBalloon) == 0x4fc, "offset of keyDefaultBalloon");
static_assert(__builtin_offsetof(PLangStrings, keyMove) == 0x50c, "offset of keyMove");
static_assert(__builtin_offsetof(PLangStrings, keySetPosition) == 0x514, "offset of keySetPosition");
static_assert(__builtin_offsetof(PLangStrings, keyMoveImage) == 0x520, "offset of keyMoveImage");
static_assert(__builtin_offsetof(PLangStrings, keySetFocus) == 0x52c, "offset of keySetFocus");
static_assert(__builtin_offsetof(PLangStrings, keyWaitInput) == 0x538, "offset of keyWaitInput");
static_assert(__builtin_offsetof(PLangStrings, keyShow) == 0x544, "offset of keyShow");
static_assert(__builtin_offsetof(PLangStrings, keyHide) == 0x54c, "offset of keyHide");
static_assert(__builtin_offsetof(PLangStrings, keySelectBalloon) == 0x554, "offset of keySelectBalloon");
static_assert(__builtin_offsetof(PLangStrings, keyClearBalloon) == 0x564, "offset of keyClearBalloon");
static_assert(__builtin_offsetof(PLangStrings, keyBlankLineSkip) == 0x574, "offset of keyBlankLineSkip");
static_assert(__builtin_offsetof(PLangStrings, trueBlank) == 0x584, "offset of trueBlank");
static_assert(__builtin_offsetof(PLangStrings, keyFontFace) == 0x58c, "offset of keyFontFace");
static_assert(__builtin_offsetof(PLangStrings, keyFontSize) == 0x598, "offset of keyFontSize");
static_assert(__builtin_offsetof(PLangStrings, keyFontWeight) == 0x5a4, "offset of keyFontWeight");
static_assert(__builtin_offsetof(PLangStrings, keyRubyFontFace) == 0x5b0, "offset of keyRubyFontFace");
static_assert(__builtin_offsetof(PLangStrings, keyRubyFontSize) == 0x5c0, "offset of keyRubyFontSize");
static_assert(__builtin_offsetof(PLangStrings, keyTextColor) == 0x5d0, "offset of keyTextColor");
static_assert(__builtin_offsetof(PLangStrings, keyBalloon) == 0x5dc, "offset of keyBalloon");
static_assert(__builtin_offsetof(PLangStrings, keyBalloonColor) == 0x5e4, "offset of keyBalloonColor");
static_assert(__builtin_offsetof(PLangStrings, keyFontSpacing) == 0x5f4, "offset of keyFontSpacing");
static_assert(__builtin_offsetof(PLangStrings, keySetLocale) == 0x600, "offset of keySetLocale");
static_assert(__builtin_offsetof(PLangStrings, keyEnableSub) == 0x60c, "offset of keyEnableSub");
static_assert(__builtin_offsetof(PLangStrings, trueSub) == 0x618, "offset of trueSub");
static_assert(__builtin_offsetof(PLangStrings, keyAlias) == 0x620, "offset of keyAlias");
static_assert(__builtin_offsetof(PLangStrings, keySetFocusOffset) == 0x628, "offset of keySetFocusOffset");
static_assert(__builtin_offsetof(PLangStrings, keySetFocusBrightness) == 0x638, "offset of keySetFocusBrightness");
static_assert(__builtin_offsetof(PLangStrings, keyEnableFocusStyle) == 0x64c, "offset of keyEnableFocusStyle");
static_assert(__builtin_offsetof(PLangStrings, trueFocus) == 0x660, "offset of trueFocus");
static_assert(__builtin_offsetof(PLangStrings, lineWait) == 0x668, "offset of lineWait");
static_assert(__builtin_offsetof(PLangStrings, lineClear) == 0x66c, "offset of lineClear");
static_assert(__builtin_offsetof(PLangStrings, waitMarker) == 0x670, "offset of waitMarker");
static_assert(__builtin_offsetof(PLangStrings, clearMarker) == 0x674, "offset of clearMarker");
static_assert(__builtin_offsetof(PLangStrings, defaultNameA) == 0x678, "offset of defaultNameA");
static_assert(__builtin_offsetof(PLangStrings, defaultNameB) == 0x688, "offset of defaultNameB");
static_assert(__builtin_offsetof(PLangStrings, defaultColor) == 0x698, "offset of defaultColor");
static_assert(__builtin_offsetof(PLangStrings, defaultLanguage) == 0x6a0, "offset of defaultLanguage");
static_assert(__builtin_offsetof(PLangStrings, fontDefaultA) == 0x6a4, "offset of fontDefaultA");
static_assert(__builtin_offsetof(PLangStrings, fontDefaultB) == 0x6b4, "offset of fontDefaultB");
static_assert(__builtin_offsetof(PLangStrings, variantSuffix) == 0x6c4, "offset of variantSuffix");
static_assert(__builtin_offsetof(PLangStrings, gotoCommand) == 0x6c8, "offset of gotoCommand");
static_assert(__builtin_offsetof(PLangStrings, gosubCommand) == 0x6d0, "offset of gosubCommand");
static_assert(__builtin_offsetof(PLangStrings, waitCommand) == 0x6d8, "offset of waitCommand");
static_assert(__builtin_offsetof(PLangStrings, balloonDynamic) == 0x6e4, "offset of balloonDynamic");
static_assert(__builtin_offsetof(PLangStrings, balloonStatic) == 0x6fc, "offset of balloonStatic");
static_assert(__builtin_offsetof(PLangStrings, localeNumberFormat) == 0x710, "offset of localeNumberFormat");
static_assert(__builtin_offsetof(PLangStrings, localePrefix) == 0x718, "offset of localePrefix");
static_assert(__builtin_offsetof(PLangStrings, localeSeparator) == 0x720, "offset of localeSeparator");
static_assert(__builtin_offsetof(PLangStrings, localeSuffix) == 0x724, "offset of localeSuffix");
static_assert(__builtin_offsetof(PLangStrings, localeOpenFailure) == 0x72c, "offset of localeOpenFailure");
static_assert(__builtin_offsetof(PLangStrings, textureId) == 0x740, "offset of textureId");
static_assert(__builtin_offsetof(PLangStrings, vmQueryId) == 0x750, "offset of vmQueryId");
static_assert(__builtin_offsetof(PLangStrings, localeReaderId) == 0x760, "offset of localeReaderId");
static_assert(__builtin_offsetof(PLangStrings, createVMName) == 0x770, "offset of createVMName");
static_assert(__builtin_offsetof(PLangStrings, loadStringTableName) == 0x780, "offset of loadStringTableName");
static_assert(__builtin_offsetof(PLangStrings, getStringLiteralName) == 0x798, "offset of getStringLiteralName");
static_assert(__builtin_offsetof(PLangStrings, setPixelShaderName) == 0x7b4, "offset of setPixelShaderName");
static_assert(__builtin_offsetof(PLangStrings, nameVMSTATE_ERROR) == 0x7cc, "offset of nameVMSTATE_ERROR");
static_assert(__builtin_offsetof(PLangStrings, nameVMSTATE_RUNNING) == 0x7e0, "offset of nameVMSTATE_RUNNING");
static_assert(__builtin_offsetof(PLangStrings, nameVMSTATE_DEAD) == 0x7f8, "offset of nameVMSTATE_DEAD");
static_assert(__builtin_offsetof(PLangStrings, nameVMSTATE_SUSPEND) == 0x80c, "offset of nameVMSTATE_SUSPEND");
static_assert(__builtin_offsetof(PLangStrings, nameEVENT_USERINPUT) == 0x824, "offset of nameEVENT_USERINPUT");
static_assert(__builtin_offsetof(PLangStrings, nameSTAGE_BALLOON) == 0x83c, "offset of nameSTAGE_BALLOON");
static_assert(__builtin_offsetof(PLangStrings, createVmArgs) == 0x850, "offset of createVmArgs");
static_assert(__builtin_offsetof(PLangStrings, loadArgs) == 0x88c, "offset of loadArgs");
static_assert(__builtin_offsetof(PLangStrings, loadInstance) == 0x8d4, "offset of loadInstance");
static_assert(__builtin_offsetof(PLangStrings, literalInstance) == 0x8e8, "offset of literalInstance");
static_assert(__builtin_offsetof(PLangStrings, literalArgs) == 0x8fc, "offset of literalArgs");
static_assert(__builtin_offsetof(PLangStrings, invalidStage) == 0x940, "offset of invalidStage");
static_assert(__builtin_offsetof(PLangStrings, interactiveName) == 0x968, "offset of interactiveName");
static_assert(__builtin_offsetof(PLangStrings, shaderArgs) == 0x974, "offset of shaderArgs");
static_assert(__builtin_offsetof(PLangStrings, getStateName) == 0x9c4, "offset of getStateName");
static_assert(__builtin_offsetof(PLangStrings, setEventName) == 0x9d0, "offset of setEventName");
static_assert(__builtin_offsetof(PLangStrings, getEventName) == 0x9dc, "offset of getEventName");
static_assert(__builtin_offsetof(PLangStrings, resetEventName) == 0x9e8, "offset of resetEventName");
static_assert(__builtin_offsetof(PLangStrings, setPositionName) == 0x9f4, "offset of setPositionName");
static_assert(__builtin_offsetof(PLangStrings, goToName) == 0xa00, "offset of goToName");
static_assert(__builtin_offsetof(PLangStrings, goSubName) == 0xa08, "offset of goSubName");
static_assert(__builtin_offsetof(PLangStrings, focusName) == 0xa10, "offset of focusName");
static_assert(__builtin_offsetof(PLangStrings, messageName) == 0xa18, "offset of messageName");
static_assert(__builtin_offsetof(PLangStrings, clearBalloonName) == 0xa20, "offset of clearBalloonName");
static_assert(__builtin_offsetof(PLangStrings, waitInputName) == 0xa30, "offset of waitInputName");
static_assert(__builtin_offsetof(PLangStrings, setValueName) == 0xa3c, "offset of setValueName");
static_assert(__builtin_offsetof(PLangStrings, execName) == 0xa40, "offset of execName");
static_assert(__builtin_offsetof(PLangStrings, getSubName) == 0xa48, "offset of getSubName");
static_assert(__builtin_offsetof(PLangStrings, getRoutineNameName) == 0xa50, "offset of getRoutineNameName");
static_assert(__builtin_offsetof(PLangStrings, invalidInteractive) == 0xa60, "offset of invalidInteractive");
static_assert(__builtin_offsetof(PLangStrings, nullVm) == 0xa74, "offset of nullVm");
static_assert(__builtin_offsetof(PLangStrings, invalidState) == 0xa80, "offset of invalidState");
static_assert(__builtin_offsetof(PLangStrings, invalidSetEvent) == 0xa94, "offset of invalidSetEvent");
static_assert(__builtin_offsetof(PLangStrings, invalidGetEvent) == 0xaa8, "offset of invalidGetEvent");
static_assert(__builtin_offsetof(PLangStrings, invalidResetEvent) == 0xabc, "offset of invalidResetEvent");
static_assert(__builtin_offsetof(PLangStrings, invalidPosition) == 0xad0, "offset of invalidPosition");
static_assert(__builtin_offsetof(PLangStrings, invalidGoto) == 0xae4, "offset of invalidGoto");
static_assert(__builtin_offsetof(PLangStrings, invalidGosub) == 0xaf8, "offset of invalidGosub");
static_assert(__builtin_offsetof(PLangStrings, focusInvalid) == 0xb0c, "offset of focusInvalid");
static_assert(__builtin_offsetof(PLangStrings, messageInvalid) == 0xb20, "offset of messageInvalid");
static_assert(__builtin_offsetof(PLangStrings, clearInvalid) == 0xb34, "offset of clearInvalid");
static_assert(__builtin_offsetof(PLangStrings, invalidWait) == 0xb48, "offset of invalidWait");
static_assert(__builtin_offsetof(PLangStrings, invalidInstanceSet) == 0xb5c, "offset of invalidInstanceSet");
static_assert(__builtin_offsetof(PLangStrings, setCommand) == 0xb70, "offset of setCommand");
static_assert(__builtin_offsetof(PLangStrings, invalidArguments) == 0xb74, "offset of invalidArguments");
static_assert(__builtin_offsetof(PLangStrings, invalidExec) == 0xb88, "offset of invalidExec");
static_assert(__builtin_offsetof(PLangStrings, executeFailed) == 0xb9c, "offset of executeFailed");
static_assert(__builtin_offsetof(PLangStrings, invalidInstanceSub) == 0xbb4, "offset of invalidInstanceSub");
static_assert(__builtin_offsetof(PLangStrings, invalidInstanceName) == 0xbc8, "offset of invalidInstanceName");

// Keep one linked copy even though multiple translation units use the names.
extern __declspec(selectany) const PLangStrings stringsData = {
    "Unknown exception", // unknownException
    "bad allocation", // badAllocation
    "plang", // moduleName
    "%s: %s", // messageFormat
    "ps_4_0", // profile
    "", // lineBlank
    "PS", // shaderEntry
    "", // lineBlankB
    "squirrel interface not found", // missing
    "", // blankA
    "", // blankB
    "", // blankC
    "Initialize failure", // failure
    "initialized", // initialized
    "released", // released
    "", // blankMessageA
    "", // blankMessageB
    {{0x7f00ded2, 0x4f71cbac, 0x86ef185, 0x7d7e99f5}}, // loggerId
    {{0xd8a1fff, 0x47e9d0b5, 0x1cbc40bf, 0x71e179c6}}, // squirrelId
    {{0x6d5c1f70, 0x48825294, 0xfc8a85be, 0x8d2c720b}}, // allocatorId
    {{0x1db3d422, 0x4f21fab9, 0x777b028b, 0x363891c0}}, // service1Id
    {{0x43b0b1cc, 0x4e4e2113, 0xac1e23ab, 0xedf0f2b6}}, // scriptId
    {{0xeef6eac0, 0x4aa73836, 0xdbff1c99, 0x26af3239}}, // service3Id
    {{0xba966f89, 0x4a31810d, 0x2e6acda5, 0xc746a5a1}}, // extraId
    {{0xf0460ee, 0x438303c7, 0x79f1cdb6, 0x4b5a88ff}}, // service2Id
    {{0xfc1c8518, 0x41ee1932, 0xed733682, 0x6766132b}}, // service4Id
    {}, // shaderData: unresolved, all zeros
    "DefineObject", // keyDefineObject
    "", // compileEmpty
    "", // gotoArg0
    "", // gotoArg1
    "Object", // keyObject
    "", // gotoArg2
    "NewObject", // keyNewObject
    "", // gosubArg0
    "", // gosubArg1
    "true", // trueDefine
    "", // gosubArg2
    "", // waitArg0
    "", // waitArg1
    "ImageFile", // keyImageFile
    "", // waitArg2
    "", // waitArg3
    "LoadImage", // keyLoadImage
    "", // balloonEmpty
    "SetImage", // keySetImage
    "", // emptyPath
    "DefineImage", // keyDefineImage
    "SetDefaultBalloon", // keySetDefaultBalloon
    "", // emptyArg0
    "DefaultBalloon", // keyDefaultBalloon
    "Move", // keyMove
    "SetPosition", // keySetPosition
    "MoveImage", // keyMoveImage
    "SetFocus", // keySetFocus
    "WaitInput", // keyWaitInput
    "Show", // keyShow
    "Hide", // keyHide
    "SelectBalloon", // keySelectBalloon
    "ClearBalloon", // keyClearBalloon
    "BlankLineSkip", // keyBlankLineSkip
    "true", // trueBlank
    "FontFace", // keyFontFace
    "FontSize", // keyFontSize
    "FontWeight", // keyFontWeight
    "RubyFontFace", // keyRubyFontFace
    "RubyFontSize", // keyRubyFontSize
    "TextColor", // keyTextColor
    "Balloon", // keyBalloon
    "BalloonColor", // keyBalloonColor
    "FontSpacing", // keyFontSpacing
    "SetLocale", // keySetLocale
    "EnableSub", // keyEnableSub
    "true", // trueSub
    "Alias", // keyAlias
    "SetFocusOffset", // keySetFocusOffset
    "SetFocusBrightness", // keySetFocusBrightness
    "EnableFocusStyle", // keyEnableFocusStyle
    "true", // trueFocus
    "@", // lineWait
    "\\@", // lineClear
    "@", // waitMarker
    "\\@", // clearMarker
    "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e", // defaultNameA
    "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e", // defaultNameB
    "white", // defaultColor
    "ja", // defaultLanguage
    "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e", // fontDefaultA
    "\x82\x6c\x82\x72\x20\x83\x53\x83\x56\x83\x62\x83\x4e", // fontDefaultB
    "_r", // variantSuffix
    "GoTo", // gotoCommand
    "GoSub", // gosubCommand
    "WaitInput", // waitCommand
    "BALLOON_TYPE_DYNAMIC", // balloonDynamic
    "BALLOON_TYPE_STATIC", // balloonStatic
    "%010u", // localeNumberFormat
    "locale/", // localePrefix
    "/", // localeSeparator
    ".txt", // localeSuffix
    "failed to open -> ", // localeOpenFailure
    {{0xb1a2aad9, 0x4da1ad7b, 0x736c378b, 0x3f6f70a1}}, // textureId
    {{0x6cb73157, 0x4e489387, 0x56fecfb1, 0x12a9d18e}}, // vmQueryId
    {{0xfc873c85, 0x41f23343, 0x41ef2c9d, 0x83136220}}, // localeReaderId
    "_plang_createvm", // createVMName
    "_plang_load_stringtable", // loadStringTableName
    "_plang_get_stringliteral", // getStringLiteralName
    "_plang_set_pixelshader", // setPixelShaderName
    "PLANG_VMSTATE_ERROR", // nameVMSTATE_ERROR
    "PLANG_VMSTATE_RUNNING", // nameVMSTATE_RUNNING
    "PLANG_VMSTATE_DEAD", // nameVMSTATE_DEAD
    "PLANG_VMSTATE_SUSPEND", // nameVMSTATE_SUSPEND
    "PLANG_EVENT_USERINPUT", // nameEVENT_USERINPUT
    "PLANG_STAGE_BALLOON", // nameSTAGE_BALLOON
    "invalid arguments (USAGE: _plang_createvm(_st_filepath))", // createVmArgs
    "invalid arguments (USAGE: _plang_load_stringtable(_vm, _st_filepath))", // loadArgs
    "invalid instance", // loadInstance
    "invalid instance", // literalInstance
    "invalid arguments (USAGE: _plang_get_stringliteral(_vm, _index))", // literalArgs
    "_plang_set_balloonshader: invalid stage", // invalidStage
    "interactive", // interactiveName
    "invalid arguments (USAGE: _plang_set_balloonshader(_stage, _shader_instance))", // shaderArgs
    "getstate", // getStateName
    "setevent", // setEventName
    "getevent", // getEventName
    "resetevent", // resetEventName
    "setposition", // setPositionName
    "goto", // goToName
    "gosub", // goSubName
    "focus", // focusName
    "message", // messageName
    "clear_balloon", // clearBalloonName
    "wait_input", // waitInputName
    "set", // setValueName
    "exec", // execName
    "getsub", // getSubName
    "getroutinename", // getRoutineNameName
    "invalid instance", // invalidInteractive
    "VM is null", // nullVm
    "invalid instance", // invalidState
    "invalid instance", // invalidSetEvent
    "invalid instance", // invalidGetEvent
    "invalid instance", // invalidResetEvent
    "invalid instance", // invalidPosition
    "invalid instance", // invalidGoto
    "invalid instance", // invalidGosub
    "invalid instance", // focusInvalid
    "invalid instance", // messageInvalid
    "invalid instance", // clearInvalid
    "invalid instance", // invalidWait
    "invalid instance", // invalidInstanceSet
    "Set", // setCommand
    "invalid arguments", // invalidArguments
    "invalid instance", // invalidExec
    "command execute failed", // executeFailed
    "invalid instance", // invalidInstanceSub
    "invalid instance", // invalidInstanceName
};

static constexpr auto &unknownException = stringsData.unknownException;
static constexpr auto &badAllocation = stringsData.badAllocation;

namespace AVS {
namespace PLangEx {
static constexpr auto &moduleName = stringsData.moduleName;
static constexpr auto &messageFormat = stringsData.messageFormat;
static constexpr auto &profile = stringsData.profile;
static constexpr auto &lineBlank = stringsData.lineBlank;
static constexpr auto &shaderEntry = stringsData.shaderEntry;
static constexpr auto &lineBlankB = stringsData.lineBlankB;
static constexpr auto &missing = stringsData.missing;
static constexpr auto &blankA = stringsData.blankA;
static constexpr auto &blankB = stringsData.blankB;
static constexpr auto &blankC = stringsData.blankC;
static constexpr auto &failure = stringsData.failure;
static constexpr auto &initialized = stringsData.initialized;
static constexpr auto &released = stringsData.released;
static constexpr auto &blankMessageA = stringsData.blankMessageA;
static constexpr auto &blankMessageB = stringsData.blankMessageB;
static constexpr auto &loggerId = stringsData.loggerId;
static constexpr auto &squirrelId = stringsData.squirrelId;
static constexpr auto &allocatorId = stringsData.allocatorId;
static constexpr auto &service1Id = stringsData.service1Id;
static constexpr auto &scriptId = stringsData.scriptId;
static constexpr auto &service3Id = stringsData.service3Id;
static constexpr auto &extraId = stringsData.extraId;
static constexpr auto &service2Id = stringsData.service2Id;
static constexpr auto &service4Id = stringsData.service4Id;
static constexpr auto &shaderData = stringsData.shaderData;
static constexpr auto &keyDefineObject = stringsData.keyDefineObject;
static constexpr auto &compileEmpty = stringsData.compileEmpty;
static constexpr auto &gotoArg0 = stringsData.gotoArg0;
static constexpr auto &gotoArg1 = stringsData.gotoArg1;
static constexpr auto &keyObject = stringsData.keyObject;
static constexpr auto &gotoArg2 = stringsData.gotoArg2;
static constexpr auto &keyNewObject = stringsData.keyNewObject;
static constexpr auto &gosubArg0 = stringsData.gosubArg0;
static constexpr auto &gosubArg1 = stringsData.gosubArg1;
static constexpr auto &trueDefine = stringsData.trueDefine;
static constexpr auto &gosubArg2 = stringsData.gosubArg2;
static constexpr auto &waitArg0 = stringsData.waitArg0;
static constexpr auto &waitArg1 = stringsData.waitArg1;
static constexpr auto &keyImageFile = stringsData.keyImageFile;
static constexpr auto &waitArg2 = stringsData.waitArg2;
static constexpr auto &waitArg3 = stringsData.waitArg3;
static constexpr auto &keyLoadImage = stringsData.keyLoadImage;
static constexpr auto &balloonEmpty = stringsData.balloonEmpty;
static constexpr auto &keySetImage = stringsData.keySetImage;
static constexpr auto &emptyPath = stringsData.emptyPath;
static constexpr auto &keyDefineImage = stringsData.keyDefineImage;
static constexpr auto &keySetDefaultBalloon = stringsData.keySetDefaultBalloon;
static constexpr auto &emptyArg0 = stringsData.emptyArg0;
static constexpr auto &keyDefaultBalloon = stringsData.keyDefaultBalloon;
static constexpr auto &keyMove = stringsData.keyMove;
static constexpr auto &keySetPosition = stringsData.keySetPosition;
static constexpr auto &keyMoveImage = stringsData.keyMoveImage;
static constexpr auto &keySetFocus = stringsData.keySetFocus;
static constexpr auto &keyWaitInput = stringsData.keyWaitInput;
static constexpr auto &keyShow = stringsData.keyShow;
static constexpr auto &keyHide = stringsData.keyHide;
static constexpr auto &keySelectBalloon = stringsData.keySelectBalloon;
static constexpr auto &keyClearBalloon = stringsData.keyClearBalloon;
static constexpr auto &keyBlankLineSkip = stringsData.keyBlankLineSkip;
static constexpr auto &trueBlank = stringsData.trueBlank;
static constexpr auto &keyFontFace = stringsData.keyFontFace;
static constexpr auto &keyFontSize = stringsData.keyFontSize;
static constexpr auto &keyFontWeight = stringsData.keyFontWeight;
static constexpr auto &keyRubyFontFace = stringsData.keyRubyFontFace;
static constexpr auto &keyRubyFontSize = stringsData.keyRubyFontSize;
static constexpr auto &keyTextColor = stringsData.keyTextColor;
static constexpr auto &keyBalloon = stringsData.keyBalloon;
static constexpr auto &keyBalloonColor = stringsData.keyBalloonColor;
static constexpr auto &keyFontSpacing = stringsData.keyFontSpacing;
static constexpr auto &keySetLocale = stringsData.keySetLocale;
static constexpr auto &keyEnableSub = stringsData.keyEnableSub;
static constexpr auto &trueSub = stringsData.trueSub;
static constexpr auto &keyAlias = stringsData.keyAlias;
static constexpr auto &keySetFocusOffset = stringsData.keySetFocusOffset;
static constexpr auto &keySetFocusBrightness = stringsData.keySetFocusBrightness;
static constexpr auto &keyEnableFocusStyle = stringsData.keyEnableFocusStyle;
static constexpr auto &trueFocus = stringsData.trueFocus;
static constexpr auto &lineWait = stringsData.lineWait;
static constexpr auto &lineClear = stringsData.lineClear;
static constexpr auto &waitMarker = stringsData.waitMarker;
static constexpr auto &clearMarker = stringsData.clearMarker;
static constexpr auto &defaultNameA = stringsData.defaultNameA;
static constexpr auto &defaultNameB = stringsData.defaultNameB;
static constexpr auto &defaultColor = stringsData.defaultColor;
static constexpr auto &defaultLanguage = stringsData.defaultLanguage;
static constexpr auto &fontDefaultA = stringsData.fontDefaultA;
static constexpr auto &fontDefaultB = stringsData.fontDefaultB;
static constexpr auto &variantSuffix = stringsData.variantSuffix;
static constexpr auto &gotoCommand = stringsData.gotoCommand;
static constexpr auto &gosubCommand = stringsData.gosubCommand;
static constexpr auto &waitCommand = stringsData.waitCommand;
static constexpr auto &balloonDynamic = stringsData.balloonDynamic;
static constexpr auto &balloonStatic = stringsData.balloonStatic;
static constexpr auto &localeNumberFormat = stringsData.localeNumberFormat;
static constexpr auto &localePrefix = stringsData.localePrefix;
static constexpr auto &localeSeparator = stringsData.localeSeparator;
static constexpr auto &localeSuffix = stringsData.localeSuffix;
static constexpr auto &localeOpenFailure = stringsData.localeOpenFailure;
static constexpr auto &textureId = stringsData.textureId;
static constexpr auto &vmQueryId = stringsData.vmQueryId;
static constexpr auto &localeReaderId = stringsData.localeReaderId;
static constexpr auto &createVMName = stringsData.createVMName;
static constexpr auto &loadStringTableName = stringsData.loadStringTableName;
static constexpr auto &getStringLiteralName = stringsData.getStringLiteralName;
static constexpr auto &setPixelShaderName = stringsData.setPixelShaderName;
static constexpr auto &nameVMSTATE_ERROR = stringsData.nameVMSTATE_ERROR;
static constexpr auto &nameVMSTATE_RUNNING = stringsData.nameVMSTATE_RUNNING;
static constexpr auto &nameVMSTATE_DEAD = stringsData.nameVMSTATE_DEAD;
static constexpr auto &nameVMSTATE_SUSPEND = stringsData.nameVMSTATE_SUSPEND;
static constexpr auto &nameEVENT_USERINPUT = stringsData.nameEVENT_USERINPUT;
static constexpr auto &nameSTAGE_BALLOON = stringsData.nameSTAGE_BALLOON;
static constexpr auto &createVmArgs = stringsData.createVmArgs;
static constexpr auto &loadArgs = stringsData.loadArgs;
static constexpr auto &loadInstance = stringsData.loadInstance;
static constexpr auto &literalInstance = stringsData.literalInstance;
static constexpr auto &literalArgs = stringsData.literalArgs;
static constexpr auto &invalidStage = stringsData.invalidStage;
static constexpr auto &interactiveName = stringsData.interactiveName;
static constexpr auto &shaderArgs = stringsData.shaderArgs;
static constexpr auto &getStateName = stringsData.getStateName;
static constexpr auto &setEventName = stringsData.setEventName;
static constexpr auto &getEventName = stringsData.getEventName;
static constexpr auto &resetEventName = stringsData.resetEventName;
static constexpr auto &setPositionName = stringsData.setPositionName;
static constexpr auto &goToName = stringsData.goToName;
static constexpr auto &goSubName = stringsData.goSubName;
static constexpr auto &focusName = stringsData.focusName;
static constexpr auto &messageName = stringsData.messageName;
static constexpr auto &clearBalloonName = stringsData.clearBalloonName;
static constexpr auto &waitInputName = stringsData.waitInputName;
static constexpr auto &setValueName = stringsData.setValueName;
static constexpr auto &execName = stringsData.execName;
static constexpr auto &getSubName = stringsData.getSubName;
static constexpr auto &getRoutineNameName = stringsData.getRoutineNameName;
static constexpr auto &invalidInteractive = stringsData.invalidInteractive;
static constexpr auto &nullVm = stringsData.nullVm;
static constexpr auto &invalidState = stringsData.invalidState;
static constexpr auto &invalidSetEvent = stringsData.invalidSetEvent;
static constexpr auto &invalidGetEvent = stringsData.invalidGetEvent;
static constexpr auto &invalidResetEvent = stringsData.invalidResetEvent;
static constexpr auto &invalidPosition = stringsData.invalidPosition;
static constexpr auto &invalidGoto = stringsData.invalidGoto;
static constexpr auto &invalidGosub = stringsData.invalidGosub;
static constexpr auto &focusInvalid = stringsData.focusInvalid;
static constexpr auto &messageInvalid = stringsData.messageInvalid;
static constexpr auto &clearInvalid = stringsData.clearInvalid;
static constexpr auto &invalidWait = stringsData.invalidWait;
static constexpr auto &invalidInstanceSet = stringsData.invalidInstanceSet;
static constexpr auto &setCommand = stringsData.setCommand;
static constexpr auto &invalidArguments = stringsData.invalidArguments;
static constexpr auto &invalidExec = stringsData.invalidExec;
static constexpr auto &executeFailed = stringsData.executeFailed;
static constexpr auto &invalidInstanceSub = stringsData.invalidInstanceSub;
static constexpr auto &invalidInstanceName = stringsData.invalidInstanceName;
} // namespace PLangEx
} // namespace AVS
