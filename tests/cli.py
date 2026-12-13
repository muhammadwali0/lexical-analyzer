import json
import subprocess
import sys
import tempfile
from pathlib import Path


def run(*args, data=b"", status=0):
    result = subprocess.run([sys.argv[1], *args], input=data, capture_output=True)
    if result.returncode != status:
        raise AssertionError((args, result.returncode, result.stderr))
    return result


source = b'if "a\\n\\\"\x00\xff"'
with tempfile.TemporaryDirectory() as directory:
    path = Path(directory) / "input.ml"
    path.write_bytes(source)
    for name in ["auto", "scalar", "dfa", "simd"]:
        args = ["--format", "json", "--backend", name]
        output = run("tokenize", path, *args).stdout
        assert output == run("tokenize", "-", *args, data=source).stdout
        tokens = json.loads(output)["tokens"]
        assert [t["type"] for t in tokens] == ["KEYWORD", "STRING", "EOF"]
        assert tokens[1]["lexeme"].encode("latin1") == source[3:]
        assert tokens[-1]["offset"] == len(source)
    run("compare", path)
    run("tokenize", path.with_suffix(".missing"), status=2)

bad = b"@\n 3.; return"
result = run("tokenize", "--recover", "--format", "json", data=bad, status=1)
report = json.loads(result.stdout)
assert report["diagnostics"][1]["column"] == 3
assert report["tokens"][1]["lexeme"] == "return"
assert b"1:1" in run("tokenize", data=bad, status=1).stderr
run("tokenize", "--backend", "unknown", status=2)
run("tokenize", "--format", status=2)
run("compare")
run("--version")
run("--help")
