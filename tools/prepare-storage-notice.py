#!/usr/bin/env python3
"""Report title-directory write failures from the private xsdk build."""
from pathlib import Path
import sys


def prepare(sdk):
    stamp = sdk / "tube360-storage-v2"
    if stamp.exists():
        return
    changes = {}

    def replace(name, before, after):
        path = sdk / "src" / name
        source = changes[path] if path in changes else path.read_text()
        if source.count(before) != 1:
            raise RuntimeError(f"Incompatible SDK storage hook: {name}: {before[:70]!r}")
        changes[path] = source.replace(before, after)

    hook = '''
extern void tube360_storage_write_failed(int error) __attribute__((weak));
'''
    upgrading = (sdk / "tube360-storage-v1").exists()
    if not upgrading:
        patch_files(replace, hook)

    log_declaration = "static HANDLE log_file;"
    report_function = '''static void report_log_failure(NTSTATUS status)
{
    static bool reported;
    if (reported || !tube360_storage_write_failed) return;
    reported = true;
    tube360_storage_write_failed(status == STATUS_DISK_FULL ? ENOSPC : EIO);
}
'''
    report_write = '''    if (!NT_SUCCESS(status) || io_status.information != length_bytes)
        report_log_failure(status);'''
    if upgrading:
        replace("log.c", "static bool log_file_failed;\n", "")
        replace("log.c", '''static void report_log_failure(NTSTATUS status)
{
    if (tube360_storage_write_failed)
        tube360_storage_write_failed(status == STATUS_DISK_FULL ? ENOSPC : EIO);
}
''', report_function)
        replace("log.c", "\t\t\tlog_file_failed = false;\n", "")
        replace("log.c", "\tif (!log_file || log_file_failed)", "\tif (!log_file)")
        replace("log.c", '''    if (tube360_storage_write_failed && (!NT_SUCCESS(status) || io_status.information != length_bytes)) {
        report_log_failure(status);
        // Evita insistir no disco em toda linha. UDP e dbgprint continuam atendidos acima.
        log_file_failed = true;
    }''', report_write)
    else:
        replace("log.c", log_declaration, log_declaration + "\n" + hook + "\n" + report_function)
        replace("log.c", "\t(void)NtWriteFile(log_file, 0, NULL, NULL, &io_status, line, (uint32_t)length_bytes, NULL);",
                "\tconst NTSTATUS status = NtWriteFile(log_file, 0, NULL, NULL, &io_status, line, (uint32_t)length_bytes, NULL);\n"
                + report_write)
        replace("log.c", '\t\txsdk_log_write("log: NtCreateFile(%s) failed:',
                '\t\tif (i == 0) report_log_failure(status);\n\t\txsdk_log_write("log: NtCreateFile(%s) failed:')

    for path, source in changes.items():
        path.write_text(source)
    stamp.write_text("title-directory and SDK file log write failure hooks\n")


def patch_files(replace, hook):
    marker = '#include "xsdk/log.h"'
    declaration = 'void tube360_report_title_write_failure(const char* path, NTSTATUS status);'
    replace("file.c", marker, marker + '\n#include <strings.h>\n' + hook + declaration + '\n' + r'''
void tube360_report_title_write_failure(const char* path, NTSTATUS status)
{
    if (!tube360_storage_write_failed) return;
    const char* image = ExLoadedImageName;
    const char* slash = image ? strrchr(image, '\\') : NULL;
    if (!strncasecmp(path, "game:", 5) ||
        (slash && !strncasecmp(path, image, (size_t)(slash - image + 1))))
        tube360_storage_write_failed(xsdk_file_errno(status));
}
''')
    replace("path.c", marker, marker + '\n' + declaration)
    replace("file.c", "\tbool directory;", "\tbool directory;\n\tbool writable;")
    replace("file.c", "\tfile->directory = directory;", "\tfile->directory = directory;\n\tfile->writable = (flags & O_ACCMODE) != O_RDONLY;")
    replace("file.c", "\t\trelease_slot(file);\n\t\txsdk_log_write(\"open:", '''
        if (((flags & O_ACCMODE) != O_RDONLY || (flags & O_CREAT)) &&
            status != STATUS_OBJECT_NAME_COLLISION)
            tube360_report_title_write_failure(resolved, status);
        release_slot(file);
        xsdk_log_write("open:''')
    replace("file.c", "\tconst NTSTATUS status = NtClose(file->handle);\n\trelease_slot(file);", '''
    const NTSTATUS status = NtClose(file->handle);
    if (!NT_SUCCESS(status) && file->writable) tube360_report_title_write_failure(file->path, status);
    release_slot(file);''')
    replace("file.c", '''\t\tNtWriteFile(file->handle, 0, NULL, NULL, &io_status, buffer, (uint32_t)length_bytes, &position);
\tif (!NT_SUCCESS(status))
\t\treturn fail_with_status(call, fd, status);''', '''\t\tNtWriteFile(file->handle, 0, NULL, NULL, &io_status, buffer, (uint32_t)length_bytes, &position);
    if (!NT_SUCCESS(status)) {
        tube360_report_title_write_failure(file->path, status);
        return fail_with_status(call, fd, status);
    }
    if (io_status.information < length_bytes) tube360_report_title_write_failure(file->path, STATUS_UNSUCCESSFUL);''')
    replace("file.c", '\treturn NT_SUCCESS(status) ? 0 : fail_with_status("fsync", fd, status);',
            '\tif (!NT_SUCCESS(status)) tube360_report_title_write_failure(file->path, status);\n'
            '\treturn NT_SUCCESS(status) ? 0 : fail_with_status("fsync", fd, status);')
    for call in ("NtCreateFile", "NtSetInformationFile"):
        failure = f'\t\treturn fail_with_status("rename: {call}", from, status);'
        replace("path.c", '\tif (!NT_SUCCESS(status))\n' + failure,
                '\tif (!NT_SUCCESS(status)) {\n'
                '\t\ttube360_report_title_write_failure(to, status);\n' + failure + '\n\t}')


if __name__ == "__main__":
    prepare(Path(sys.argv[1]))
