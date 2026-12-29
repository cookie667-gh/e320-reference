"""Generate the viewer catalog from the versioned E320 IFR export."""
import argparse
import csv
import hashlib
import io
import json
from collections import Counter, defaultdict
from pathlib import Path

GUID = "78D3BC87-78A3-4996-B813-1844050889F7"
NAMES = ("forms", "questions", "options", "statements", "varstores", "conditions")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def literal(text):
    clean = "".join(c if c in "\n\t" or ord(c) >= 32 and ord(c) != 127 else "?"
                    for c in text).replace("\t", " ")
    return "L" + json.dumps(clean, ensure_ascii=False)


def constant_result(expression):
    """Fold only typed literals and supported pure operators."""
    if expression.get("encoding") != "postfix":
        return None
    stack = []
    for ins in expression.get("instructions", []):
        op = ins["op"]
        if op == "UINT64":
            operand = ins.get("operand", {})
            value = operand.get("hex", "")
            if operand.get("type") != "uint64" or not value.startswith("0x") or len(value) != 18:
                return None
            try:
                stack.append(int(value, 16))
            except ValueError:
                return None
        elif op in ("TRUE", "FALSE"):
            stack.append(op == "TRUE")
        elif op in ("EQUAL", "NOT_EQUAL", "AND", "OR") and len(stack) >= 2:
            right, left = stack.pop(), stack.pop()
            if op in ("EQUAL", "NOT_EQUAL") and type(left) is type(right):
                stack.append((left == right) if op == "EQUAL" else (left != right))
            elif op in ("AND", "OR") and type(left) is type(right) is bool:
                stack.append((left and right) if op == "AND" else (left or right))
            else:
                return None
        else:
            return None
    return bool(stack[0]) if len(stack) == 1 and stack[0] in (0, 1) else None


def suppressed(intervals, form, offset):
    return any(start <= offset < end for start, end in intervals.get(form, ()))


def suppression_ranges(conditions, model, forms):
    nodes = {n["id"]: n for n in model["ifr_nodes"]}
    expressions = {c["id"]: c for c in model["conditions"]}
    form_bounds = {f["id"]: (int(f["pe"], 16), int(f["end_pe"], 16)) for f in forms}
    intervals = defaultdict(list)
    verdicts = {}
    for c in conditions:
        if c["kind"] != "SUPPRESS_IF":
            continue
        key = "ifr:" + c["pe"]
        condition = expressions.get(key)
        require(condition and condition["kind"] == c["kind"] and condition["form_id"] == c["form"],
                "SUPPRESS_IF does not match IFR model")
        verdict = constant_result(condition["expression"])
        verdicts[c["pe"]] = verdict
        if verdict is not True:
            continue
        start, end = int(c["body_pe"], 16), int(c["end_pe"], 16)
        scope_start, scope_end = form_bounds[c["form"]]
        body = condition["body_node_ids"]
        require(scope_start < int(c["pe"], 16) < start < end <= scope_end
                and nodes[key]["end_id"] == "ifr:" + c["end_pe"]
                and body and nodes[body[0]]["pe_offset"] == c["body_pe"],
                "unverified constant SUPPRESS_IF bounds")
        intervals[c["form"]].append((start, end))
    return intervals, verdicts


def generate(root):
    path = root / "artifacts/e320-advanced-ifr/v0.1"
    files = [path / f"{name}.tsv" for name in NAMES] + [root / "results/advanced-viewer-v1.json"]
    forms, questions, options, statements, stores, conditions = [
        list(csv.DictReader(io.StringIO(p.read_text(encoding="utf-8")), delimiter="\t"))
        for p in files[:-1]
    ]
    model = json.loads(files[-1].read_text())
    require(model["schema"] == "e320.advanced.ifr" and model["schema_version"] == 1
            and model["formset"]["guid"].upper() == GUID, "unexpected formset")
    form_ids = [r["id"] for r in forms]
    require(len(set(form_ids)) == len(forms) == 35 and form_ids[0] == "0x0001"
            and form_ids == [f["id"] for f in model["forms"]], "invalid forms")
    model_questions = {q["id"]: q for q in model["questions"]}
    require(len({q["qid"] for q in questions}) == len(questions) == 419
            and {q["qid"] for q in questions} == {q["id"] for q in model["questions"]}, "invalid questions")
    require((len(options), len(statements), len(stores), len(conditions)) == (900, 20, 11, 648),
            "unexpected catalog totals")
    stores = {s["id"]: s for s in stores}
    for key, name, size, guid in (
        ("0x0001", "Setup", 775, "4DFBBAAB-1392-4FDE-ABB8-C41CC5AD7D5D"),
        ("0x0002", "System", 21, "E947FCF9-DD01-4965-B808-32A7B6815657"),
    ):
        s = stores[key]
        require(s["kind"] == "VARSTORE" and (s["name"], int(s["size"]), s["guid"].upper())
                == (name, size, guid), "unsupported store definition")
    model_options = {o["id"]: o for o in model["options"]}
    choices = defaultdict(list)
    for o in options:
        option = model_options.get("ifr:" + o["pe"])
        value = int(o["value"])
        require(option is not None and option["question_id"] == o["qid"]
                and o["type"] == "0x00" and option["value"]["type"] == "uint8"
                and 0 <= value <= 0xFF and int(option["value"]["hex"], 16) == value
                and option["text_token"] == o["string_id"], "option differs from IFR model")
        choices[o["qid"]].append(o)
    require(set(choices) <= {q["qid"] for q in questions}, "orphan option")

    suppressed_ranges, verdicts = suppression_ranges(conditions, model, forms)

    def state(c):
        return {True: "constant true: hidden", False: "constant false"}.get(verdicts.get(c["pe"]), "unknown")

    def guards(form, pe):
        pos = int(pe, 16)
        return [f'{c["kind"]} @ {c["pe"]}: {c["expression"]} [{state(c)}]'
                for c in conditions if c["form"] == form and int(c["body_pe"], 16) <= pos < int(c["end_pe"], 16)]

    buckets = defaultdict(list)
    option_rows = []
    for q in questions + statements:
        form = q["form"]
        require(form in form_ids, "orphan question or statement")
        title = q["prompt"].strip() or "[untitled entry]"
        info = [f'{q.get("qid", "")} {q["kind"]} | IFR PE {q["pe"]}']
        if not q["prompt"].strip():
            info.append(f'empty title token {q["prompt_id"]}')
        if q["help"]:
            info.append("Help: " + q["help"])
        if q.get("text2"):
            info.append(q["text2"])
        store = q.get("store", "")
        width = int(q.get("width_bytes") or 0)
        offset = int(q.get("offset") or "0", 16)
        bank = 0
        if store and store != "0x0000":
            require(store in stores, "unknown store")
            item = stores[store]
            location = ("+" + q["offset"]) if q.get("offset") else q.get("var_name") or "unmapped"
            info.append(f'{item["kind"]} {store} {item["resolved_variable_name"]} {location}, width {width or "unknown"}')
        if q["kind"] in ("NUMERIC", "ONE_OF"):
            require(store in ("0x0001", "0x0002") and q["offset"] and width in (1, 2, 4)
                    and offset + width <= int(stores[store]["size"]), "unverified numeric storage")
            item_model = model_questions[q["qid"]]
            require(item_model["kind"] == q["kind"] and
                    item_model["storage"] == {"varstore_id": store, "byte_offset": q["offset"]} and
                    item_model["numeric"]["width_bytes"] == width, "model and TSV numeric storage differ")
            bank = int(store, 16)
        ref = q.get("ref_form")
        require(not ref or ref in form_ids, "unresolved navigation")
        if ref:
            info.append(f"Target: {ref} (conditional when guarded)")
        item_guards = guards(form, q["pe"])
        info.extend(item_guards)
        opts = choices.get(q.get("qid"), [])
        require(len(opts) == int(q.get("options") or 0), "option count mismatch")
        if "qid" in q:
            require(["ifr:" + o["pe"] for o in opts] == model_questions[q["qid"]]["option_ids"],
                    "option order differs from IFR model")
        if suppressed(suppressed_ranges, form, int(q["pe"], 16)):
            continue
        hidden = [o for o in opts if suppressed(suppressed_ranges, form, int(o["pe"], 16))]
        hidden_values = {int(o["value"]) for o in hidden}
        opts = [o for o in opts if o not in hidden]
        if hidden:
            info.append(f"Statically hidden options: {len(hidden)}.")
        if not opts and q["kind"] == "ONE_OF":
            info.append("Options unavailable.")
        first_option = len(option_rows)
        for o in opts:
            value = int(o["value"])
            label = f'{value} (0x{value:02X}) | {o["text"] or "[empty option title]"}'
            option_guards = [g for g in guards(form, o["pe"]) if g not in item_guards]
            option_rows.append((value, label, "\n".join("    " + g for g in option_guards), value in hidden_values))
        entry = (title, "\n".join(info), bank, offset, width, int(ref, 16) if ref else 0,
                 first_option, len(opts), q["help"], q.get("text2") or "")
        buckets[form].append((int(q["pe"], 16), entry))
    out = ["/* Generated by catalog.py from versioned IFR evidence. */"]
    for p in files:
        out.append(f"/* {hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name} */")
    banks = defaultdict(int)
    capacity = max(len(label.encode("utf-16-le")) // 2 for _, label, _, _ in option_rows) + 5
    out.append(f"#define OPTION_LINE_CAPACITY {capacity}")
    out.append("STATIC CONST OPTION Options[] = {")
    for value, label, option_guards, shadowed in option_rows:
        out.append(f"  {{{value}, {literal(label)}, {literal(option_guards)}, {int(shadowed)}}},")
    out.append("};\nSTATIC CONST ITEM Items[] = {")
    for f in form_ids:
        for _, (title, detail, bank, offset, width, ref, first, count, help_text, text2) in sorted(buckets[f]):
            banks[(bank, width if bank else 0)] += 1
            out.append(f"  {{{literal(title)}, {literal(detail)}, {bank}, {offset}, {width}, {ref}, {first}, {count}, {literal(help_text)}, {literal(text2)}}},")
    out.append("};\nSTATIC CONST FORM Forms[] = {")
    start = 0
    titles = Counter(f["title"] for f in forms)
    prompts = {q["qid"]: q["prompt"].strip() for q in questions}
    for f in forms:
        size = len(buckets[f["id"]])
        parent = f["parent"]
        require(not parent or parent in form_ids, "unresolved parent form")
        guard_lines = [f'{c["pe"]} {c["kind"]}: {c["expression"]} [{state(c)}]\n'
                       f'Parent {c["parent_pe"]}, references {c["inputs"] or "-"}'
                       for c in conditions if c["form"] == f["id"]]
        guards_text = literal("\n".join(guard_lines) or "No catalogued conditions.")
        title = f["title"].strip()
        if titles[f["title"]] > 1 and prompts.get(f["ref_qid"]) not in (None, "", title):
            title += " / " + prompts[f["ref_qid"]]
        out.append(f'  {{{literal(title)}, {int(f["id"], 16)}, {int(parent, 16) if parent else 0}, {start}, {size}, {guards_text}}},')
        start += size
    out.append("};")
    return "\n".join(out) + "\n", dict(banks)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    cli.add_argument("output", type=Path)
    args = cli.parse_args()
    content, counts = generate(args.root)
    args.output.write_text(content, encoding="utf-8")
    print("Items by store and width:", counts)
