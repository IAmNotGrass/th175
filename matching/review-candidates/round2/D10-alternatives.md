# D10 析构代码替代方案：退回

基线 lang_squirrel3.1 两次静态构建通过（136 个插件函数、156 条登记）。首次候选和以下两个独立候选各复编两次，均在异常节所属函数或处理器长度检查阶段失败，退出码 2；未产生有效匹配报告。三种候选都不合入。

A，仅替换析构内部原判断，SHA256 eed3a0f7add1ea4e8d9666d106b2e1787494d87f44f43a9461443f69591cb8d9：
```cpp
        if (value.type & 0x08000000) {
            Ref *reference = value.payloadAs<Ref *>();
            if (reference && --reference->references == 0)
                reference->release();
        }
```

B，仅替换析构内部原判断，SHA256 d8ebb22cef76a04293ce05cc2f0356784cfeb53919f6446d147c2f571a607a60：
```cpp
        Ref *reference = (value.type & 0x08000000) ? value.payloadAs<Ref *>() : nullptr;
        if (reference && --reference->references == 0)
            reference->release();
```

此处源码质量目标仍有效，但原编译条件、异常处理代码生成及外部所有权契约需进一步考证。未新增匹配覆盖率。
