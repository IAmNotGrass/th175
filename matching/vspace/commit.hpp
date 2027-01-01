namespace AVS {
namespace VSpace {
extern const char commitTextInvalid[] = "invalid arguments.";
extern const char commitTextX[] = "x";
extern const char commitTextY[] = "y";
extern const char commitTextScaleX[] = "scale_x";
extern const char commitTextScaleY[] = "scale_y";
extern const char commitTextLeft[] = "left";
extern const char commitTextTop[] = "top";
extern const char commitTextWidth[] = "width";
extern const char commitTextHeight[] = "height";
extern const char commitTextShape[] = "shape";
extern const char commitTextMask[] = "maskbits";
extern const char commitTextBarrier[] = "barrier";
extern const char commitTextAngle[] = "angle";
extern const char commitTextFrames[] = "frameset";
extern const char commitErrorX[] = "\"x\" is not found.";
extern const char commitErrorY[] = "\"y\" is not found.";
extern const char commitErrorScaleX[] = "\"scale_x\" is not found.";
extern const char commitErrorScaleY[] = "\"scale_y\" is not found.";
extern const char commitErrorLeft[] = "\"left\" is not found.";
extern const char commitErrorTop[] = "\"top\" is not found.";
extern const char commitErrorWidth[] = "\"width\" is not found.";
extern const char commitErrorHeight[] = "\"height\" is not found.";
extern const char commitErrorShape[] = "\"shape\" is not found.";
extern const char commitErrorMask[] = "\"maskbits\" is not found.";
extern const char commitErrorBarrier[] = "\"barrier\" is not found.";
extern const char commitErrorAngle[] = "\"angle\" is not found.";
extern const char commitErrorFrames[] = "\"frameset\" is not found.";

struct CommitReader : IUnknown {
    virtual void unused3() = 0;
    virtual void unused4() = 0;
    virtual void unused5() = 0;
    virtual void unused6() = 0;
    virtual void unused7() = 0;
    virtual int integer(void *) = 0;
    virtual float number(void *) = 0;
    virtual void unused10() = 0;
    virtual void unused11() = 0;
    virtual void unused12() = 0;
    virtual void unused13() = 0;
    virtual void field(void *, int, void **) = 0;
    virtual int readInteger(void *, int) = 0;
};
struct CommitFrame {
    unsigned shape;
    float left, top, width, height, angle;
};
static_assert(sizeof(CommitFrame) == 0x18, "frame stride");
struct CommitFrames {
    unsigned padding[3];
    short count, reserved;
    static constexpr short capacity = 16;
    CommitFrame frames[capacity];
};
struct CommitFrameSource : IUnknown {
    virtual void unused3() = 0;
    virtual void unused4() = 0;
    virtual void unused5() = 0;
    virtual void unused6() = 0;
    virtual void unused7() = 0;
    virtual void unused8() = 0;
    virtual void unused9() = 0;
    virtual void unused10() = 0;
    virtual void unused11() = 0;
    virtual void unused12() = 0;
    virtual void unused13() = 0;
    virtual void unused14() = 0;
    virtual void unused15() = 0;
    virtual void unused16() = 0;
    virtual void unused17() = 0;
    virtual void unused18() = 0;
    virtual void unused19() = 0;
    virtual void unused20() = 0;
    virtual void unused21() = 0;
    virtual void unused22() = 0;
    virtual void unused23() = 0;
    virtual void unused24() = 0;
    virtual void unused25() = 0;
    virtual void unused26() = 0;
    virtual void getFrames(CommitFrames **) = 0;
};
extern const Id commitFrameId = {{0x3f0bb542, 0x483dc151, 0xcdad6297, 0xbf3089f0}};

// Resolve the current reader at each use, including after VM calls.
inline CommitReader *commitReader() {
    return static_cast<CommitReader *>(scriptSupport);
}

inline void readField(void *context, const HostOutput<CommitData> &cache,
                      void *CommitData::*member, const char *name) {
    cache.get()->*member = nullptr;
    scriptHost->pushString(context, name, -1);
    commitReader()->field(context, -2, &(cache.get()->*member));
    scriptHost->pop(context, 1);
}

int __cdecl commitCallback(void *context) {
    if (scriptHost->getTop(context) != 2)
        return scriptHost->throwError(context, commitTextInvalid);
    EntityHandle handle{};
    scriptHost->getInteger(context, 2, &handle.value);
    // A successful lookup here requires a live cache from registCallback.
    HostOutput<CommitData> data;
    if (sceneService->getUserData(handle.get(), &data.value) >= 0) {
        unsigned flags = 0;
        sceneService->getFlags(handle.get(), &flags);
        int savedTop = scriptHost->getTop(context);
        scriptHost->pushObject(context, data->object);
        int generation = commitReader()->readInteger(context, -1);
        // Read cached fields again on every call, resolving names only after a generation change.
        int x = 0, y = 0;
        if (flags & updatePosition) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::x, commitTextX);
                readField(context, data, &CommitData::y, commitTextY);
            }
            if (data->x) {
                x = commitReader()->integer(data->x);
            } else {
                return scriptHost->throwError(context, commitErrorX);
            }
            if (data->y) {
                y = commitReader()->integer(data->y);
            } else {
                return scriptHost->throwError(context, commitErrorY);
            }
        }
        float scaleX = 1.0f, scaleY = 1.0f;
        if (flags & updateScale) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::scaleX, commitTextScaleX);
                readField(context, data, &CommitData::scaleY, commitTextScaleY);
            }
            if (data->scaleX) {
                scaleX = commitReader()->number(data->scaleX);
            } else {
                return scriptHost->throwError(context, commitErrorScaleX);
            }
            if (data->scaleY) {
                scaleY = commitReader()->number(data->scaleY);
            } else {
                return scriptHost->throwError(context, commitErrorScaleY);
            }
        }
        int width = 0, height = 0, left = 0, top = 0;
        if (flags & updateBounds) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::left, commitTextLeft);
                readField(context, data, &CommitData::top, commitTextTop);
                readField(context, data, &CommitData::width, commitTextWidth);
                readField(context, data, &CommitData::height, commitTextHeight);
            }
            if (data->left) {
                left = commitReader()->integer(data->left);
            } else {
                return scriptHost->throwError(context, commitErrorLeft);
            }
            if (data->top) {
                top = commitReader()->integer(data->top);
            } else {
                return scriptHost->throwError(context, commitErrorTop);
            }
            if (data->width) {
                width = commitReader()->integer(data->width);
            } else {
                return scriptHost->throwError(context, commitErrorWidth);
            }
            if (data->height) {
                height = commitReader()->integer(data->height);
            } else {
                return scriptHost->throwError(context, commitErrorHeight);
            }
        }
        int shape = 0;
        if (flags & updateShape) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::shape, commitTextShape);
            }
            if (data->shape) {
                shape = commitReader()->integer(data->shape);
            } else {
                return scriptHost->throwError(context, commitErrorShape);
            }
        }
        unsigned mask = 0;
        if (flags & updateMask) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::mask, commitTextMask);
            }
            if (data->mask) {
                mask = commitReader()->integer(data->mask);
            } else {
                return scriptHost->throwError(context, commitErrorMask);
            }
        }
        unsigned barrier = 15;
        if (flags & updateBarrier) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::barrier, commitTextBarrier);
            }
            if (data->barrier) {
                barrier = commitReader()->integer(data->barrier);
            } else {
                return scriptHost->throwError(context, commitErrorBarrier);
            }
        }
        float angle = 0.0f;
        if (flags & updateAngle) {
            if (data->generation != generation) {
                readField(context, data, &CommitData::angle, commitTextAngle);
            }
            if (data->angle) {
                angle = commitReader()->number(data->angle);
            } else {
                return scriptHost->throwError(context, commitErrorAngle);
            }
        }
        IUnknown *frames = nullptr;
        if (flags & updateFrames) {
            scriptHost->pushString(context, commitTextFrames, -1);
            if (scriptHost->slot17c(context, -2) < 0) {
                scriptHost->setTop(context, savedTop);
                return scriptHost->throwError(context, commitErrorFrames);
            }
            scriptHost->getPointer(context, -1, &frames);
            if (!frames)
                scriptHost->slot12c(context, -1, &frames, 0);
            scriptHost->pop(context, 1);
        }

        if (flags & updatePosition)
            sceneService->setPosition(handle.get(), x, y);
        if (flags & updateScale)
            sceneService->setScale(handle.get(), scaleX, scaleY);
        if (flags & updateBounds)
            sceneService->setBounds(handle.get(), left, top, width, height);
        if (flags & updateShape)
            sceneService->setShape(handle.get(), shape);
        if (flags & updateMask)
            sceneService->setMask(handle.get(), mask);
        if (flags & updateBarrier)
            sceneService->setGroup(handle.get(), barrier);
        if (flags & updateAngle)
            sceneService->setAngle(handle.get(), angle);
        if (flags & updateFrames) {
            Entity *owner = handle.get();
            if (owner->resource != frames) {
                if (owner->resource)
                    owner->resource->release();
                owner->resource = frames;
                if (owner->resource)
                    owner->resource->retain();
            }
            if (frames) {
                HostOutput<CommitFrameSource> source;
                frames->query(commitFrameId, &source.value);
                if (source.get()) {
                    CommitFrames *list = nullptr;
                    source->getFrames(&list);
                    if (list) {
                        for (short i = 0; i < CommitFrames::capacity; ++i) {
                            unsigned bit = 1u << i;
                            if (i < list->count) {
                                const CommitFrame &frame = list->frames[i];
                                Entity *child = sceneService->findChild(handle.get(), bit);
                                if (frame.shape) {
                                    if (!child)
                                        child = sceneService->addChild(handle.get(), bit);
                                    sceneService->setShape(child, frame.shape);
                                    sceneService->setBounds(
                                        child, static_cast<int>(frame.left), static_cast<int>(frame.top),
                                        static_cast<int>(frame.width), static_cast<int>(frame.height));
                                    sceneService->setAngle(child, frame.angle);
                                    sceneService->setMask(child, mask);
                                } else if (child) {
                                    sceneService->removeChild(handle.get(), bit);
                                }
                            } else {
                                sceneService->removeChild(handle.get(), bit);
                            }
                        }
                    } else {
                        sceneService->clearChildren(handle.get());
                    }
                    source->release();
                } else {
                    sceneService->clearChildren(handle.get());
                }
            } else {
                sceneService->clearChildren(handle.get());
            }
        }
        data->generation = generation;
        scriptHost->setTop(context, savedTop);
    }
    return 0;
}
} // namespace VSpace
} // namespace AVS
