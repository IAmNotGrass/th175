// Standalone x86 ABI model for code generation only. No CRT headers or game data.
namespace abi {
struct Message {
    const char* text;
    bool owned;
};

extern "C" void __cdecl __std_exception_copy(const Message*, Message*) noexcept;
extern "C" void __cdecl __std_exception_destroy(Message*) noexcept;

class Exception {
public:
    Exception(const Exception&) noexcept;
    virtual ~Exception() noexcept { __std_exception_destroy(&message); }
    virtual const char* what() const noexcept;

protected:
    explicit Exception(const char* literal) noexcept : message{} { message.text = literal; }
    Message message;
};

Exception::Exception(const Exception& source) noexcept : message{} {
    __std_exception_copy(&source.message, &message);
}

const char* Exception::what() const noexcept {
    return message.text ? message.text : "Unknown exception";
}

class BadAlloc : public Exception {
public:
    BadAlloc() noexcept;
    BadAlloc(const BadAlloc&) noexcept;
};

BadAlloc::BadAlloc() noexcept : Exception("bad allocation") {}
BadAlloc::BadAlloc(const BadAlloc& source) noexcept : Exception(source) {}

static_assert(sizeof(Message) == 8 && sizeof(Exception) == 12 && sizeof(BadAlloc) == 12, "x86 only");
} // namespace abi
