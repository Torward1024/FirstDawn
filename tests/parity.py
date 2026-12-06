"""Independent backlog integrity checks; no original assets or native images are read."""
import copy
import importlib.util
import json
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("parity", ROOT / "tools/check_parity.py")
parity = importlib.util.module_from_spec(spec)
spec.loader.exec_module(parity)


class ParityTests(unittest.TestCase):
    def setUp(self):
        self.registry = json.loads((ROOT / "docs/parity.json").read_text(encoding="utf-8"))
        self.rules = json.loads((ROOT / "assets/data/rules.json").read_text(encoding="utf-8"))
        self.header = (ROOT / "src/game/Game.h").read_text(encoding="utf-8")

    def validate(self):
        parity.validate(self.registry, self.rules, self.header)

    def test_current_inventory(self):
        self.validate()
        parity.validate_status_documents(self.registry)
        self.assertEqual(parity.render(self.registry),
                         (ROOT / "docs/PARITY_STATUS.md").read_text(encoding="utf-8"))

    def test_new_content_cannot_escape_audit(self):
        for name in parity.CATALOGS:
            with self.subTest(catalog=name):
                original = self.rules[name]
                self.rules[name] = original + [{"id": "new_content"}]
                with self.assertRaisesRegex(ValueError, "Catalog coverage"):
                    self.validate()
                self.rules[name] = original
        self.rules["technologies"][0]["effects"]["new_effect"] = 1
        with self.assertRaisesRegex(ValueError, "Effect coverage"):
            self.validate()

    def test_declared_command_needs_a_status(self):
        self.header = self.header.replace("enum class Order {", "enum class Order { NewOrder,")
        with self.assertRaisesRegex(ValueError, "Order coverage"):
            self.validate()

    def test_duplicate_id_and_dangling_screen(self):
        self.registry["requirements"].append(copy.deepcopy(self.registry["requirements"][0]))
        with self.assertRaisesRegex(ValueError, "Duplicate requirement"):
            self.validate()
        self.registry["requirements"].pop()
        self.registry["requirements"][0]["screens"] = ["nonexistent"]
        with self.assertRaisesRegex(ValueError, "Unknown screen"):
            self.validate()

    def test_dependency_cycles_and_missing_dependencies(self):
        self.registry["packages"][0]["depends_on"] = [self.registry["packages"][-1]["id"]]
        with self.assertRaisesRegex(ValueError, "dependency must precede"):
            self.validate()
        self.registry["packages"][0]["depends_on"] = ["nonexistent"]
        with self.assertRaisesRegex(ValueError, "dependency must precede"):
            self.validate()

    def test_completion_requires_evidence_and_comparison(self):
        self.registry["requirements"][0]["status"] = "verified"
        self.registry["requirements"][0].pop("comparison", None)
        with self.assertRaisesRegex(ValueError, "Verified requirement needs"):
            self.validate()
        self.registry["requirements"][0]["status"] = "unresearched"
        self.registry["native_modules"][1]["status"] = "verified"
        self.registry["native_modules"][1].pop("semantic_map", None)
        with self.assertRaisesRegex(ValueError, "complete semantic map"):
            self.validate()

    def test_native_region_cannot_disappear(self):
        self.registry["native_modules"].pop()
        with self.assertRaisesRegex(ValueError, "Native module coverage"):
            self.validate()

    def test_config_export_preserves_empty_and_escaped_values(self):
        self.assertEqual(list(parity.leaves({"a/b": {"~": []}, "false": False, "rows": [None, {}]})),
                         [{"pointer": "/a~1b/~0", "value": []},
                          {"pointer": "/false", "value": False},
                          {"pointer": "/rows/0", "value": None},
                          {"pointer": "/rows/1", "value": {}}])


if __name__ == "__main__":
    unittest.main()
