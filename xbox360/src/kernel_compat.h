#ifndef VIB360_KERNEL_COMPAT_H
#define VIB360_KERNEL_COMPAT_H

#include <xtl.h>

/* The Xbox 360 XDK's public XTL headers omit several native kernel
   declarations used by the optical-drive CD-DA reader. These declarations
   match the Xbox 360 kernel ABI (not desktop Win32's NtCreateFile ABI). */
#ifndef NTAPI
#define NTAPI __stdcall
#endif

typedef LONG NTSTATUS;

#ifndef NT_SUCCESS
#define NT_SUCCESS(Status) (((NTSTATUS)(Status)) >= 0)
#endif

#ifndef STATUS_PENDING
#define STATUS_PENDING ((NTSTATUS)0x00000103L)
#endif

#ifndef FILE_OPEN
#define FILE_OPEN 0x00000001
#endif
#ifndef FILE_SYNCHRONOUS_IO_NONALERT
#define FILE_SYNCHRONOUS_IO_NONALERT 0x00000020
#endif

typedef struct _VIB_ANSI_STRING {
    USHORT Length;
    USHORT MaximumLength;
    PCHAR Buffer;
} ANSI_STRING, *PANSI_STRING;

typedef struct _VIB_OBJECT_ATTRIBUTES {
    HANDLE RootDirectory;
    PANSI_STRING ObjectName;
    ULONG Attributes;
} OBJECT_ATTRIBUTES, *POBJECT_ATTRIBUTES;

typedef struct _VIB_IO_STATUS_BLOCK {
    union {
        NTSTATUS Status;
        PVOID Pointer;
    };
    ULONG_PTR Information;
} IO_STATUS_BLOCK, *PIO_STATUS_BLOCK;

#ifdef __cplusplus
extern "C" {
#endif
NTSTATUS NTAPI NtCreateFile(
    PHANDLE FileHandle,
    ACCESS_MASK DesiredAccess,
    POBJECT_ATTRIBUTES ObjectAttributes,
    PIO_STATUS_BLOCK IoStatusBlock,
    PLARGE_INTEGER AllocationSize,
    ULONG FileAttributes,
    ULONG ShareAccess,
    ULONG CreateDisposition,
    ULONG CreateOptions);
NTSTATUS NTAPI NtClose(HANDLE Handle);
PVOID NTAPI MmAllocatePhysicalMemoryEx(
    DWORD Flags, DWORD Size, DWORD Protect, PVOID PhysicalAddress,
    DWORD MaximumAddress, DWORD Alignment);
DWORD NTAPI MmFreePhysicalMemory(DWORD Type, PVOID BaseAddress);
DWORD NTAPI XexGetModuleHandle(CHAR *ModuleName, PHANDLE ModuleHandle);
DWORD NTAPI XexGetProcedureAddress(HANDLE ModuleHandle, DWORD Ordinal, PVOID *Address);
#ifdef __cplusplus
}
#endif

#endif
