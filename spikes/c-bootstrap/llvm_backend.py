"""Resident LLVM C API backend for the x86-64 Linux bootstrap experiment."""

import ctypes as C


class Backend:
    def __init__(self, library):
        self.llvm = C.CDLL(str(library))
        pointer = C.c_void_p
        output = C.POINTER(pointer)
        string = C.c_char_p
        integer = C.c_int
        size = C.c_size_t
        signatures = {
            "LLVMContextCreate": (pointer,),
            "LLVMContextDispose": (None, pointer),
            "LLVMDisposeMessage": (None, pointer),
            "LLVMDisposeModule": (None, pointer),
            "LLVMDisposeMemoryBuffer": (None, pointer),
            "LLVMGetBufferStart": (pointer, pointer),
            "LLVMGetBufferSize": (size, pointer),
            "LLVMCreateMemoryBufferWithMemoryRangeCopy": (pointer, string, size, string),
            "LLVMParseIRInContext": (integer, pointer, pointer, output, output),
            "LLVMVerifyModule": (integer, pointer, integer, output),
            "LLVMGetTargetFromTriple": (integer, string, output, output),
            "LLVMCreateTargetMachine": (pointer, pointer, string, string, string, integer, integer, integer),
            "LLVMDisposeTargetMachine": (None, pointer),
            "LLVMCreateTargetDataLayout": (pointer, pointer),
            "LLVMDisposeTargetData": (None, pointer),
            "LLVMSetModuleDataLayout": (None, pointer, pointer),
            "LLVMSetTarget": (None, pointer, string),
            "LLVMTargetMachineEmitToMemoryBuffer": (integer, pointer, pointer, integer, output, output),
        }
        for suffix in ("TargetInfo", "Target", "TargetMC", "AsmPrinter"):
            signatures[f"LLVMInitializeX86{suffix}"] = (None,)
        for name, signature in signatures.items():
            function = getattr(self.llvm, name)
            function.restype = signature[0]
            function.argtypes = signature[1:]
        for suffix in ("TargetInfo", "Target", "TargetMC", "AsmPrinter"):
            getattr(self.llvm, f"LLVMInitializeX86{suffix}")()
        self.triple = b"x86_64-unknown-linux-gnu"
        target = pointer()
        self.check(self.llvm.LLVMGetTargetFromTriple, self.triple, C.byref(target))
        # LLVMCodeGenLevelNone, LLVMRelocPIC and LLVMCodeModelDefault.
        self.machine = self.llvm.LLVMCreateTargetMachine(target, self.triple, b"x86-64", b"", 0, 2, 0)
        if not self.machine:
            raise RuntimeError("LLVM could not create the x86-64 target machine")
        self.layout = self.llvm.LLVMCreateTargetDataLayout(self.machine)

    def check(self, operation, *args):
        error = C.c_void_p()
        status = operation(*args, C.byref(error))
        if error.value:
            message = C.string_at(error).decode("utf-8", errors="replace")
            self.llvm.LLVMDisposeMessage(error)
        else:
            message = "no diagnostic"
        if status:
            raise RuntimeError(f"{operation.__name__}: {message}")

    def emit(self, ir):
        llvm = self.llvm
        context = llvm.LLVMContextCreate()
        module = C.c_void_p()
        binary = C.c_void_p()
        try:
            # The legacy LLVMParseIRInContext entry point consumes this buffer.
            source = llvm.LLVMCreateMemoryBufferWithMemoryRangeCopy(ir, len(ir), b"unit")
            self.check(llvm.LLVMParseIRInContext, context, source, C.byref(module))
            llvm.LLVMSetTarget(module, self.triple)
            llvm.LLVMSetModuleDataLayout(module, self.layout)
            # LLVMReturnStatusAction.
            self.check(llvm.LLVMVerifyModule, module, 2)
            error = C.c_void_p()
            status = llvm.LLVMTargetMachineEmitToMemoryBuffer(
                self.machine, module, 1, C.byref(error), C.byref(binary))
            message = C.string_at(error).decode("utf-8", errors="replace") if error.value else ""
            if error.value:
                llvm.LLVMDisposeMessage(error)
            if status:
                raise RuntimeError(f"LLVM could not emit object code: {message}")
            return C.string_at(llvm.LLVMGetBufferStart(binary), llvm.LLVMGetBufferSize(binary))
        finally:
            if binary.value:
                llvm.LLVMDisposeMemoryBuffer(binary)
            if module.value:
                llvm.LLVMDisposeModule(module)
            llvm.LLVMContextDispose(context)

    def close(self):
        self.llvm.LLVMDisposeTargetData(self.layout)
        self.llvm.LLVMDisposeTargetMachine(self.machine)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()
