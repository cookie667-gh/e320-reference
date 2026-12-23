"""Decode exported EFI_HII_PACKAGE_LIST_HEADER data without firmware services."""

import argparse
import hashlib
import json
from pathlib import Path
import re
from uuid import UUID

ADVANCED = "78D3BC87-78A3-4996-B813-1844050889F7"
LANGUAGES = ("en-US", "fr-FR", "ja-JP", "ko-KR")
MAX_LIST = 2 * 1024 * 1024
MAX_NODES = 100_000
OPS = {
    0x01: "FORM", 0x02: "SUBTITLE", 0x03: "TEXT", 0x05: "ONE_OF", 0x06: "CHECKBOX",
    0x07: "NUMERIC", 0x08: "PASSWORD", 0x09: "ONE_OF_OPTION", 0x0A: "SUPPRESS_IF",
    0x0C: "ACTION", 0x0E: "FORM_SET", 0x0F: "REF", 0x15: "AND", 0x16: "OR",
    0x17: "NOT", 0x19: "GRAY_OUT_IF", 0x1C: "STRING", 0x1E: "DISABLE_IF",
    0x23: "ORDERED_LIST", 0x24: "VARSTORE", 0x25: "VARSTORE_NAME_VALUE",
    0x26: "VARSTORE_EFI", 0x29: "END", 0x2F: "EQUAL", 0x30: "NOT_EQUAL",
    0x33: "LESS_THAN", 0x40: "QUESTION_REF1", 0x42: "UINT8", 0x43: "UINT16",
    0x44: "UINT32", 0x45: "UINT64", 0x46: "TRUE", 0x47: "FALSE",
    0x5B: "DEFAULT", 0x5C: "DEFAULTSTORE", 0x5F: "GUID", 0x60: "SECURITY",
}
GUARDS = {"SUPPRESS_IF", "GRAY_OUT_IF", "DISABLE_IF"}
QUESTIONS = {"ONE_OF", "CHECKBOX", "NUMERIC", "PASSWORD", "ACTION", "REF", "STRING", "ORDERED_LIST"}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def uint(data, offset, width):
    require(0 <= offset <= len(data) - width, f"truncated {width}-byte field at {offset:#x}")
    return int.from_bytes(data[offset:offset + width], "little")


def guid(data, offset):
    return str(UUID(bytes_le=data[offset:offset + 16])).upper()


def hx(value):
    return f"0x{value:04X}"


def node_id(offset):
    return "ifr:" + hx(offset)


def token(value):
    return hx(value) if value else None


def question_id(value):
    return f"Q{value:04X}"


def ascii_z(data, start, end):
    stop = data.find(b"\0", start, end)
    require(stop >= start, "unterminated ASCII string")
    return data[start:stop].decode("ascii")


def split_packages(data):
    require(24 <= len(data) <= MAX_LIST, "package list outside length limits")
    require(uint(data, 16, 4) == len(data), "package list length differs from file length")
    packages = []
    position = 20
    while position < len(data):
        require(position <= len(data) - 4, "truncated package header")
        size = uint(data, position, 3)
        kind = data[position + 3]
        require(4 <= size <= len(data) - position, f"invalid package length at {position:#x}")
        packages.append((position, kind, data[position:position + size]))
        position += size
        if kind == 0xDF:
            require(size == 4 and position == len(data), "invalid END package")
            return guid(data, 0), packages
    raise ValueError("missing END package")


def strings_from(package):
    require(len(package) >= 48, "truncated string package")
    header, position = uint(package, 4, 4), uint(package, 8, 4)
    require(48 <= header <= position < len(package), "invalid string header/stream offset")
    language = ascii_z(package, 46, header)
    require(language, "empty language")
    strings, current = {}, 1

    def add(text):
        nonlocal current
        require(current <= 0xFFFF, "string token overflow")
        strings[token(current)] = text
        current += 1

    while position < len(package):
        kind = package[position]
        position += 1
        if kind == 0:
            require(position == len(package), "string bytes after END")
            return {"language": language, "strings": strings, "complete": True}
        if kind in (0x21, 0x22):
            width = 2 if kind == 0x21 else 1
            current += uint(package, position, width)
            require(current <= 0x10000, "string token overflow")
            position += width
            continue
        if kind == 0x20:
            original = token(uint(package, position, 2))
            require(original in strings, "unresolved string duplicate")
            add(strings[original])
            position += 2
            continue
        if kind not in (0x14, 0x15, 0x16, 0x17):
            return {"language": language, "strings": strings, "complete": False,
                    "error": f"unsupported string block {kind:#x} at {position - 1:#x}"}
        if kind in (0x15, 0x17):
            require(position < len(package), "truncated font identifier")
            position += 1
        count = uint(package, position, 2) if kind in (0x16, 0x17) else 1
        if kind in (0x16, 0x17):
            position += 2
        for _ in range(count):
            begin = position
            while uint(package, position, 2):
                position += 2
            add(package[begin:position].decode("utf-16le"))
            position += 2
    raise ValueError("missing END string block")


def parse_ifr(package, offset):
    nodes, stack = [], []
    position = 4
    while position < len(package):
        require(len(nodes) < MAX_NODES and position <= len(package) - 2, "IFR header or count limit")
        opcode, flags = package[position:position + 2]
        size, scoped = flags & 0x7F, bool(flags & 0x80)
        require(2 <= size <= len(package) - position, f"invalid IFR length at {offset + position:#x}")
        identifier = node_id(offset + position)
        name = OPS.get(opcode, "UNKNOWN")
        entry = {"id": identifier, "kind": name, "opcode": f"0x{opcode:02X}",
                 "package_list_offset": offset + position, "length": size, "opens_scope": scoped}
        if name == "END":
            require(stack and size == 2 and not scoped, "unpaired or invalid IFR END")
            parent = stack.pop()
            parent["end_id"] = identifier
            entry["closes_id"] = parent["id"]
        entry["parent_id"] = stack[-1]["id"] if stack else None
        payload = package[position:position + size]
        if name != "END":
            entry["raw_hex"] = payload.hex()
        if scoped:
            stack.append(entry)
        nodes.append(entry)
        position += size
    require(not stack, "unterminated IFR scope")
    return nodes


def parse_list(data):
    identity, packages = split_packages(data)
    outcome = {"package_list_guid": identity, "packages": []}
    for offset, kind, package in packages:
        item = {"offset": offset, "type": kind, "bytes": len(package),
                "sha256": hashlib.sha256(package).hexdigest(),
                "state": "raw-only"}
        try:
            if kind == 2:
                item["ifr_nodes"] = parse_ifr(package, offset)
                item["formsets"] = []
                for node in item["ifr_nodes"]:
                    if node["kind"] == "FORM_SET":
                        payload = bytes.fromhex(node["raw_hex"])
                        require(len(payload) >= 23, "truncated IFR FORM_SET")
                        item["formsets"].append({"node_id": node["id"], "guid": guid(payload, 2)})
                item["state"] = "structural"
            elif kind == 4:
                item.update(strings_from(package))
                item["state"] = "decoded" if item["complete"] else "partial"
        except ValueError as error:
            item.update(state="malformed", error=str(error))
        outcome["packages"].append(item)
    return outcome


def project_advanced(capture):
    """Adapt observed Advanced data to viewer v1 only when its required fields exist."""
    targets = [(package, formset) for package in capture["packages"]
               if package["state"] == "structural"
               for formset in package.get("formsets", []) if formset["guid"] == ADVANCED]
    if not targets:
        return None
    require(len(targets) == 1, "multiple Advanced formsets")
    package, formset = targets[0]
    languages = {}
    for entry in capture["packages"]:
        if entry["type"] == 4 and entry.get("language") in LANGUAGES:
            name = entry["language"]
            require(entry["state"] == "decoded" and name not in languages, f"incomplete or duplicate {name}")
            languages[name] = entry["strings"]
    require(set(languages) == set(LANGUAGES), "required Advanced languages not available")

    root_id = formset["node_id"]
    nodes = package["ifr_nodes"]
    positions = {node["id"]: index for index, node in enumerate(nodes)}
    root_index = positions[root_id]
    root = nodes[root_index]
    raw = bytes.fromhex(root["raw_hex"])
    require("end_id" in root and len(raw) >= 23 + 16 * (raw[22] & 3), "unscoped or short formset")
    nodes = nodes[root_index:positions[root["end_id"]] + 1]
    by_id = {node["id"]: node for node in nodes}
    children = {}
    for node in nodes:
        if node["kind"] != "END":
            children.setdefault(node["parent_id"], []).append(node["id"])

    forms, questions, statements, conditions, stores = {}, [], [], [], {}
    owners, paths, question_by_node = {}, {}, {}
    options, defaults, default_stores = [], [], []
    for node in nodes:
        kind, identifier, parent = node["kind"], node["id"], node["parent_id"]
        payload = bytes.fromhex(node.get("raw_hex", ""))
        owner = owners.get(parent)
        path = paths.get(parent, [])
        base = {"id": identifier, "node_id": identifier, "form_id": owner, "condition_ids": path}
        if kind == "FORM":
            owner = hx(uint(payload, 2, 2))
            require(owner not in forms, "duplicate form ID")
            forms[owner] = {"id": owner, "node_id": identifier,
                            "title_token": token(uint(payload, 4, 2)), "statement_ids": []}
        elif kind in GUARDS:
            require("end_id" in node and len(children.get(identifier, [])) >= 2, "incomplete condition body")
            expression_root, *body = children[identifier]
            first = positions[expression_root] - root_index
            expression_node = by_id[expression_root]
            limit = positions[expression_node["end_id"]] - root_index if "end_id" in expression_node else first + 1
            operands = nodes[first:limit]
            instructions = [operand_data(item) for item in operands]
            expression = {"encoding": "postfix" if all(instructions) else "opaque_ifr",
                          "instruction_ids": [item["id"] for item in operands],
                          "instructions": instructions if all(instructions) else None}
            conditions.append(dict(base, kind=kind, expression=expression, body_node_ids=body))
            path = [*path, identifier]
        elif kind in QUESTIONS or kind in ("TEXT", "SUBTITLE"):
            require(owner in forms, "statement outside form")
            item = dict(base, kind=kind, prompt_token=token(uint(payload, 2, 2)),
                        help_token=token(uint(payload, 4, 2)))
            if kind in QUESTIONS:
                store, selector = uint(payload, 8, 2), uint(payload, 10, 2)
                item.update(id=question_id(uint(payload, 6, 2)), current_value=None,
                            storage={"varstore_id": hx(store), "selector": selector} if store else None,
                            option_ids=[], default_ids=[])
                if kind == "REF" and len(payload) == 15:
                    item["target_form_id"] = hx(uint(payload, 13, 2))
                questions.append(item)
                question_by_node[identifier] = item
            else:
                if kind == "TEXT":
                    item["secondary_text_token"] = token(uint(payload, 6, 2))
                statements.append(item)
            forms[owner]["statement_ids"].append(item["id"])
        elif kind in ("VARSTORE", "VARSTORE_EFI", "VARSTORE_NAME_VALUE"):
            if kind == "VARSTORE":
                store, identity = uint(payload, 18, 2), guid(payload, 2)
                info = {"kind": "buffer", "name": ascii_z(payload, 22, len(payload)),
                        "size_bytes": uint(payload, 20, 2)}
            else:
                store, identity = uint(payload, 2, 2), guid(payload, 4)
                info = {"kind": "efi_legacy" if kind == "VARSTORE_EFI" and len(payload) == 24
                        else "other", "name": None}
                if info["kind"] == "efi_legacy":
                    info.update(attributes=f"0x{uint(payload,20,4):08X}", size_bytes=None)
            require(hx(store) not in stores, "duplicate VarStore ID")
            stores[hx(store)] = dict(info, id=hx(store), guid=identity, node_id=identifier)
        elif kind == "DEFAULTSTORE":
            default_stores.append({"id": hx(uint(payload, 4, 2)), "node_id": identifier,
                                   "title_token": token(uint(payload, 2, 2))})
        elif kind in ("ONE_OF_OPTION", "DEFAULT") and parent in question_by_node:
            question = question_by_node[parent]
            entry = dict(base, question_id=question["id"])
            if kind == "ONE_OF_OPTION":
                value_type = uint(payload, 5, 1)
                flags = uint(payload, 4, 1)
                entry.update(text_token=token(uint(payload, 2, 2)), flags=f"0x{flags:02X}",
                             declared_default_store_ids=[hx(store) for store, bit in enumerate((0x10, 0x20))
                                                         if flags & bit],
                             value=typed_uint(payload, 6, value_type))
                options.append(entry)
                question["option_ids"].append(identifier)
            else:
                entry.update(default_store_id=hx(uint(payload, 2, 2)),
                             value=typed_uint(payload, 5, uint(payload, 4, 1)))
                defaults.append(entry)
                question["default_ids"].append(identifier)
        owners[identifier], paths[identifier] = owner, path

    require(len({item["id"] for item in questions}) == len(questions), "duplicate question ID")
    require("0x0001" in forms, "missing viewer start form")
    for question in questions:
        storage = question["storage"]
        if storage:
            store = stores.get(storage["varstore_id"], {})
            selector = storage.pop("selector")
            if store.get("kind") == "efi_legacy":
                storage["variable_name_token"] = token(selector)
                store["name"] = languages["en-US"].get(token(selector))
            elif store.get("kind") == "buffer":
                storage["byte_offset"] = hx(selector)
            else:
                storage["selector_raw"] = hx(selector)

    return {"schema": "e320.advanced.ifr", "schema_version": 1,
            "source": {"value_source": "runtime_hii", "offset_space": "package_list"},
            "package_list_guid": capture["package_list_guid"],
            "formset": dict(formset, title_token=token(uint(raw, 18, 2)), help_token=token(uint(raw, 20, 2)),
                            start_form_id="0x0001", class_guids=[guid(raw, 23 + i * 16) for i in range(raw[22] & 3)]),
            "strings": languages, "forms": list(forms.values()), "questions": questions,
            "statements": statements, "varstores": list(stores.values()), "conditions": conditions,
            "options": options, "defaults": defaults, "default_stores": default_stores, "ifr_nodes": nodes}


def typed_uint(raw, offset, code):
    if code not in range(4):
        return {"encoding": "opaque_ifr", "type_code": code}
    width = 1 << code
    return {"type": f"uint{width * 8}", "hex": f"0x{uint(raw, offset,width):0{width * 2}X}"}


def operand_data(node):
    name = node["kind"]
    item = {"op": name, "node_id": node["id"]}
    raw = bytes.fromhex(node.get("raw_hex", ""))
    if name == "QUESTION_REF1":
        item["question_id"] = question_id(uint(raw, 2, 2))
    elif name == "SECURITY":
        item["permission_guid"] = guid(raw, 2)
    elif name in ("UINT8", "UINT16", "UINT32", "UINT64"):
        item["operand"] = typed_uint(raw, 2, ("UINT8", "UINT16", "UINT32", "UINT64").index(name))
    elif name not in {"AND", "OR", "NOT", "EQUAL", "NOT_EQUAL", "LESS_THAN", "TRUE", "FALSE"}:
        return None
    return item


def summarize(model):
    return {"forms": [item["id"] for item in model["forms"]], "languages": sorted(model["strings"]),
            "varstores": [(item["id"], item["guid"]) for item in model["varstores"]],
            "questions": [item["id"] for item in model["questions"]],
            "condition_types": sorted(item["kind"] for item in model["conditions"])}


def analyze_report(directory, output, reference=None):
    report = json.loads((directory / "report.json").read_text(encoding="utf-8"))
    require((report.get("schema"), report.get("version")) == ("e320.inspector.report", 1), "unknown report schema")
    output.mkdir(parents=True, exist_ok=True)
    inventories = []
    baseline = summarize(json.loads(reference.read_text(encoding="utf-8"))) if reference else None
    for entry in report["hii"]["lists"]:
        file = entry.get("file")
        record = {"id": entry["id"], "capture": entry}
        inventories.append(record)
        if file is None:
            continue
        require(re.fullmatch(r"HII-[0-9]{4}\.bin", file), "unsafe package filename")
        try:
            with (directory / file).open("rb") as stream:
                raw = stream.read(MAX_LIST + 1)
            capture = parse_list(raw)
            record.update(capture)
            viewer = project_advanced(capture)
            if viewer:
                viewer["source"]["capture_profile"] = report["profile"]
                viewer["source"]["package_sha256"] = hashlib.sha256(raw).hexdigest()
                target = output / f"{Path(file).stem}-advanced.json"
                save_json(target, viewer)
                record["advanced_viewer"] = target.name
                if baseline is not None:
                    record["reference_equal_fields"] = {key: value == baseline[key]
                                                         for key, value in summarize(viewer).items()}
        except (OSError, ValueError) as error:
            record["error"] = str(error)
    save_json(output / "hii-inspection.json",
              {"schema": "e320.inspector.hii", "version": 1, "package_lists": inventories})
    return inventories


def save_json(path, data):
    path.write_text(json.dumps(data, ensure_ascii=True, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("report_dir", type=Path)
    parser.add_argument("output_dir", type=Path)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    try:
        analyze_report(args.report_dir, args.output_dir, args.reference)
    except (OSError, ValueError, KeyError) as error:
        parser.exit(2, f"{error}\n")


if __name__ == "__main__":
    main()
