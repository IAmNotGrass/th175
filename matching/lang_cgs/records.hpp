#pragma once
// Shared x86 program records, included inside AVS::CGS.
struct Label {
    char reserved[0x108];
    char name[256];
    int target;
    int tail[2];
};
static_assert(sizeof(Label) == 0x214, "label stride");
struct Frame {
    int type;
    unsigned index;
    double number;
    Frame *pointer;
    unsigned flags;
};
static_assert(sizeof(Frame) == 24, "VM frame stride");
struct Binding {
    unsigned offset;
    Frame *frame;
};
struct Instruction {
    unsigned char data[24];
};
struct Record {
    unsigned char data[0x114];
};
struct IdentifierData {
    int flags;
    unsigned char data[0x104];
    int index;
    int tail[2];
};
static_assert(sizeof(IdentifierData) == 0x114, "identifier data stride");
