"""Check full cross-revision JSON output for each workload at the common size."""
import json
import subprocess

from study import BUILD, SEEDS, cases
from corpus import generate


def stream(build, backend, data, malformed):
    command = [BUILD / build / "lexer", "tokenize", "-", "--format", "json",
               "--backend", backend, "--recover"]
    result = subprocess.run(command, input=data, capture_output=True)
    if result.returncode != int(malformed):
        raise RuntimeError((command, result.returncode, result.stderr))
    return result.stdout


if __name__ == "__main__":
    workloads = sorted({name for name, size, *_ in cases() if size == 65536})
    for name in workloads:
        for seed in SEEDS:
            data = generate(name, 65536, seed)
            malformed = name == "malformed" or name.startswith("density-error-")
            reference = stream("baseline", "scalar", data, malformed)
            parsed = json.loads(reference)
            if bool(parsed["diagnostics"]) != malformed:
                raise ValueError((name, seed, "unexpected diagnostics"))
            for token in parsed["tokens"]:
                start = token["offset"]
                if token["lexeme"].encode("latin1") != data[start:start + token["length"]]:
                    raise ValueError((name, seed, start))
            for build, backend in [("baseline", "dfa"), ("gcc", "scalar"), ("gcc", "dfa")]:
                if stream(build, backend, data, malformed) != reference:
                    raise ValueError((build, backend, name, seed))
    print(f"Verified {len(workloads)} workloads across {len(SEEDS)} seeds")
