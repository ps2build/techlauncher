#pragma once

namespace Storage
{
    // The frame thread calls this function before `StartWorker`. The file "input.script" in the folder of `program`
    // is wanted only if `program` is a path on "host:". It does not open any file.
    void StartInputScript(const char* program);

    // The worker thread calls this function. It reads the wanted file one time and logs the lines that are not valid.
    // It then gives the script to the pad. A missing or unreadable file is logged one time.
    void ServiceInputScript();
} // namespace Storage
