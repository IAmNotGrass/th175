#pragma once
namespace AVS {
namespace Regex {
struct IRegexAPI : public IUnknown {
    virtual bool match(const char *, const char *) = 0;
    virtual bool search(const char *, const char *) = 0;
};
class RegexAPI : public IRegexAPI {
  public:
    long references = 1;
    int __stdcall query(const Id &, void **) override;
    unsigned __stdcall retain() override;
    unsigned __stdcall release() override;
    bool match(const char *, const char *) override;
    bool search(const char *, const char *) override;
    virtual ~RegexAPI() {}
};
static_assert(sizeof(RegexAPI) == 8, "x86");
} // namespace Regex
} // namespace AVS
