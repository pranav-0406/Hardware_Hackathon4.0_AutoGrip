"""Inspect an Edge Impulse Arduino library ZIP before it is installed. Read-only.

Nothing is extracted or executed. Prints the facts needed for ModelConfig.h and
fails (exit 1) when the export does not match what PS01Controller expects:
96x96 input, three labels terminal_block/solder_spool/empty, 9216-value RGB frame.
Run:  python -I tools/CheckEdgeImpulseExport.py path\\to\\export.zip
"""
import re
import sys
import zipfile
from hashlib import sha256
from pathlib import Path

LABELS = {"terminal_block", "solder_spool", "empty"}
MAX_TEXT = 4_000_000


def define(text, name):
    m = re.search(r"#define\s+%s\s+(.+)" % re.escape(name), text)
    return m.group(1).split("//")[0].strip() if m else None


def inspect(path):
    path = Path(path)
    report = {"problems": [], "notes": []}
    report["sha256"] = sha256(path.read_bytes()).hexdigest()
    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        headers = [n for n in names if re.search(r"(^|/)src/[^/]+_inferencing\.h$", n)]
        meta = [n for n in names if n.endswith("model-parameters/model_metadata.h")]
        if len(headers) != 1:
            report["problems"].append("expected exactly one src/*_inferencing.h, found %d" % len(headers))
            return report
        report["header"] = headers[0].rsplit("/", 1)[-1]
        report["library_dir"] = headers[0].split("/src/")[0]
        if not meta:
            report["problems"].append("model-parameters/model_metadata.h missing")
            return report
        info = z.getinfo(meta[0])
        if info.file_size > MAX_TEXT:
            report["problems"].append("model_metadata.h unexpectedly large")
            return report
        text = z.read(meta[0]).decode("utf-8", "replace")
    report["files"] = len(names)
    w, h = define(text, "EI_CLASSIFIER_INPUT_WIDTH"), define(text, "EI_CLASSIFIER_INPUT_HEIGHT")
    frame = define(text, "EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE")
    count = define(text, "EI_CLASSIFIER_LABEL_COUNT")
    quant = define(text, "EI_CLASSIFIER_TFLITE_INPUT_QUANTIZED")
    arena = define(text, "EI_CLASSIFIER_TFLITE_ARENA_SIZE")
    engine = define(text, "EI_CLASSIFIER_INFERENCING_ENGINE")
    labels = set(re.findall(r'"([^"]+)"', define(text, "EI_CLASSIFIER_LABELS") or ""))
    report.update(width=w, height=h, frame=frame, label_count=count, labels=sorted(labels),
                  input_quantized=quant, arena_bytes=arena, engine=engine)
    if (w, h) != ("96", "96"):
        report["problems"].append("input must be 96x96, got %sx%s" % (w, h))
    if frame != "9216":
        report["problems"].append("DSP input frame must be 9216 (96*96 RGB packed), got %s" % frame)
    if count != "3" or labels != LABELS:
        report["problems"].append("labels must be exactly %s, got %s" % (sorted(LABELS), sorted(labels)))
    if quant != "1":
        report["notes"].append("input is not int8-quantized (EI_CLASSIFIER_TFLITE_INPUT_QUANTIZED=%s); the plan assumes int8" % quant)
    # Edge Impulse orders labels alphabetically; the controller must map by NAME, not index.
    report["label_order"] = list(re.findall(r'"([^"]+)"', define(text, "EI_CLASSIFIER_LABELS") or ""))
    return report


def main(argv):
    if len(argv) != 2:
        print(__doc__)
        return 2
    r = inspect(argv[1])
    for k in ("sha256", "header", "library_dir", "width", "height", "frame", "labels", "input_quantized",
              "arena_bytes", "engine", "label_order"):
        if k in r:
            print("%-16s %s" % (k, r[k]))
    for n in r["notes"]:
        print("NOTE", n)
    for p in r["problems"]:
        print("PROBLEM", p)
    if r["problems"]:
        return 1
    print("\nModelConfig.h:\n  #define PS01_HAVE_MODEL 1\n  #define PS01_MODEL_HEADER <%s>" % r["header"])
    print("\nThis checks the export metadata only. It says nothing about accuracy. "
          "Record the SHA-256 above in EdgeImpulse/deployment/.")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
