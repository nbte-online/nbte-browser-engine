"""qtwebkit.py SRC - source edits for QtWebKit 5.212 on QNX 6.5 (static Qt 5.15 without QProcess, libc++ without
localization). Idempotent. Run with python3 -I (the sources are downloaded data)."""
import sys, os
src = sys.argv[1]

def edit(rel, old, new):
    p = os.path.join(src, rel)
    s = open(p, encoding="utf-8").read()
    if new in s:
        return
    if old not in s:
        sys.exit("patch target not found in %s: %r" % (rel, old[:60]))
    open(p, "w", encoding="utf-8").write(s.replace(old, new, 1))
    print("patched", rel)

# qtbase here has QT_FEATURE_process off; WebKit uses QProcess only for WebKit2 child processes (WebKit2 is off)
edit("Source/WTF/wtf/qt/WorkQueueQt.cpp",
     """void WorkQueue::dispatchOnTermination(QProcess* process, std::function<void()> function)
{
    WorkQueue::WorkItemQt* itemQt = new WorkQueue::WorkItemQt(this, process, SIGNAL(finished(int, QProcess::ExitStatus)), function);
    itemQt->moveToThread(m_workThread);
}""",
     """#if QT_CONFIG(process)   /* QNX 6.5 port: no QProcess */
void WorkQueue::dispatchOnTermination(QProcess* process, std::function<void()> function)
{
    WorkQueue::WorkItemQt* itemQt = new WorkQueue::WorkItemQt(this, process, SIGNAL(finished(int, QProcess::ExitStatus)), function);
    itemQt->moveToThread(m_workThread);
}
#endif""")

# no pthread_getattr_np on QNX 6.5: the thread's TLS block sits at the top of its stack and holds the stack's low
# end at offset 32 (measured: probe/stack.c, main and created threads)
edit("Source/WTF/wtf/StackBounds.cpp",
     """#elif OS(UNIX)

void StackBounds::initialize()
{
    void* stackBase = 0;""",
     """#elif OS(QNX)

extern "C" void* __tls(void);

void StackBounds::initialize()   /* QNX 6.5 port */
{
    void** tls = static_cast<void**>(__tls());
    m_bound = tls[8];        // __stackaddr: lowest address of this thread's stack
    m_origin = tls;          // the TLS block is placed at the top of the stack
}

#elif OS(UNIX)

void StackBounds::initialize()
{
    void* stackBase = 0;""")

# no _SC_PHYS_PAGES on QNX 6.5: the NBT Evo has 1 GB, the browser must not plan for more than half
edit("Source/WTF/wtf/RAMSize.cpp",
     """#elif OS(UNIX)
    long pages = sysconf(_SC_PHYS_PAGES);""",
     """#elif OS(QNX)
    return ramSizeGuess;   /* QNX 6.5 port */
#elif OS(UNIX)
    long pages = sysconf(_SC_PHYS_PAGES);""")

# OS(QNX): WTF knows no QNX; it stays OS(UNIX) too (qnx-cc defines __unix__)
edit("Source/WTF/wtf/Platform.h",
     """/* OS(LINUX) - Linux */
#ifdef __linux__""",
     """/* OS(QNX) - QNX Neutrino (QNX 6.5 port) */
#ifdef __QNXNTO__
#define WTF_OS_QNX 1
#endif

/* OS(LINUX) - Linux */
#ifdef __linux__""")

# Python 3.9+ dropped json.load(encoding=...)
edit("Source/JavaScriptCore/generate-bytecode-files",
     """json.load(bytecodeFile, encoding = "utf-8")""",
     """json.load(bytecodeFile)""")

# Ruby 3.2 removed Object#=~ (it returned nil); offlineasm compares any token with =~
edit("Source/JavaScriptCore/offlineasm/parser.rb",
     """require "self_hash"
""",
     """require "self_hash"

class Object   # Ruby 3.2+ removed Object#=~, which returned nil (QNX 6.5 port build fix)
    def =~(other)
        nil
    end
end unless Object.method_defined?(:=~)
""")

# no nl_langinfo in the QNX 6.5 libc
edit("Source/WTF/wtf/Platform.h",
     """#define HAVE_ERRNO_H 1
#define HAVE_LANGINFO_H 1""",
     """#define HAVE_ERRNO_H 1
#if !OS(QNX)   /* QNX 6.5 port: no nl_langinfo */
#define HAVE_LANGINFO_H 1
#endif""")

# another thread's registers: no pthread_getattr_np; the sp comes from the ucontext the suspend signal saved
edit("Source/JavaScriptCore/heap/MachineStackMarker.cpp",
     """    // FIXME: this function is non-portable; other POSIX systems may have different np alternatives
    pthread_getattr_np(platformThread, &regs.attribute);
#endif
    regs.machineContext = suspendedMachineContext;""",
     """#if !OS(QNX)   /* QNX 6.5 port: stackPointer() reads arm_sp instead */
    // FIXME: this function is non-portable; other POSIX systems may have different np alternatives
    pthread_getattr_np(platformThread, &regs.attribute);
#endif
#endif
    regs.machineContext = suspendedMachineContext;""")
edit("Source/JavaScriptCore/heap/MachineStackMarker.cpp",
     """#elif defined(__GLIBC__) && ENABLE(JIT)

#if CPU(X86)
    return reinterpret_cast<void*>((uintptr_t) regs.machineContext.gregs[REG_ESP]);""",
     """#elif (defined(__GLIBC__) && ENABLE(JIT)) || OS(QNX)   /* QNX 6.5 port: glibc-named mcontext_t */

#if CPU(X86)
    return reinterpret_cast<void*>((uintptr_t) regs.machineContext.gregs[REG_ESP]);""")

# FELightingNEON is GNU-as inline asm (vmov.u32 r, r, s, s) that clang's integrated assembler rejects
for f in ("Source/WebCore/platform/graphics/filters/FELighting.cpp",
          "Source/WebCore/platform/graphics/cpu/arm/filters/FELightingNEON.cpp",
          "Source/WebCore/platform/graphics/cpu/arm/filters/FELightingNEON.h"):
    edit(f, "#if CPU(ARM_NEON) && CPU(ARM_TRADITIONAL) && COMPILER(GCC_OR_CLANG)",
         "#if CPU(ARM_NEON) && CPU(ARM_TRADITIONAL) && COMPILER(GCC_OR_CLANG) && !OS(QNX)   /* QNX 6.5 port: clang as */")

# ICU 68+ no longer defines TRUE/FALSE unless asked
edit("Source/cmake/OptionsQt.cmake",
     "add_definitions(-DBUILDING_QT__=1)\n",
     "add_definitions(-DBUILDING_QT__=1)\nadd_definitions(-DU_DEFINE_FALSE_AND_TRUE=1)   # QNX 6.5 port: ICU 74\n")

# qtbase here is built without QClipboard (no clipboard on the head unit); only the inspector's "copy link" uses it
edit("Source/WebKit/qt/WidgetSupport/InspectorClientWebPage.cpp",
     """            QApplication::clipboard()->setText(hitTestResult.element().attribute(QStringLiteral("data-url")));""",
     """#if QT_CONFIG(clipboard)   /* QNX 6.5 port */
            QApplication::clipboard()->setText(hitTestResult.element().attribute(QStringLiteral("data-url")));
#endif""")

# QNX traps unaligned word loads (SIGBUS BUS_ADRALN). The magic-number patterns and masks are string literals that the
# linker may place at any byte address, so the word-wise compare is only safe when all three pointers are aligned.
edit("Source/WebCore/platform/network/MIMESniffing.cpp",
     """    if (!isPointerTypeAlignmentOkay(static_cast<const uint32_t*>(static_cast<const void*>(data))))
        return maskedCompareSlowCase(info, data);""",
     """    if (!isPointerTypeAlignmentOkay(static_cast<const uint32_t*>(static_cast<const void*>(data)))
        || !isPointerTypeAlignmentOkay(static_cast<const uint32_t*>(static_cast<const void*>(info.pattern)))
        || !isPointerTypeAlignmentOkay(static_cast<const uint32_t*>(static_cast<const void*>(info.mask))))   /* QNX 6.5 port */
        return maskedCompareSlowCase(info, data);""")

# QNX 6.5 libc: free() of posix_memalign blocks (JSC CopiedBlock, 32 KB aligned) corrupts the free lists
# (SIGBUS/SIGSEGV in __flist_dequeue_bin on youtube.com). Over-allocate with malloc and keep the base pointer.
edit("Source/WTF/wtf/FastMalloc.cpp",
     """void* fastAlignedMalloc(size_t alignment, size_t size) 
{
    void* p = nullptr;
    posix_memalign(&p, alignment, size);
    return p;
}

void fastAlignedFree(void* p) 
{
    free(p);
}""",
     """void* fastAlignedMalloc(size_t alignment, size_t size) 
{
    /* QNX 6.5 port: own aligned allocation, libc's memalign blocks break free() */
    if (alignment < sizeof(void*))
        alignment = sizeof(void*);
    char* base = static_cast<char*>(malloc(size + alignment + sizeof(void*)));
    if (!base)
        return nullptr;
    uintptr_t a = (reinterpret_cast<uintptr_t>(base) + sizeof(void*) + alignment - 1) & ~(uintptr_t)(alignment - 1);
    reinterpret_cast<void**>(a)[-1] = base;
    return reinterpret_cast<void*>(a);
}

void fastAlignedFree(void* p) 
{
    if (p)
        free(reinterpret_cast<void**>(p)[-1]);
}""")
