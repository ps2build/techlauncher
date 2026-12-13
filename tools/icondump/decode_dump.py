import base64
import sys

# decode_dump.py <stdout.txt> <out dir>: writes every "DUMP <path> size N" ... "DUMP <path> end" block as a file.
src, out = sys.argv[1], sys.argv[2]
name = None
chunks = []
for line in open(src, encoding="latin-1"):
    line = line.strip()
    if line.startswith("DUMP ") and " size " in line:
        name = line[5:line.rindex(" size ")]
        chunks = []
    elif line.startswith("B64 ") and name:
        chunks.append(line[4:])
    elif line.startswith("DUMP ") and line.endswith(" end") and name:
        data = base64.b64decode("".join(chunks))
        target = name.split(":", 1)[-1].strip("/").replace("/", "__")
        open(f"{out}/{target}", "wb").write(data)
        print(name, len(data), "->", target)
        name = None
