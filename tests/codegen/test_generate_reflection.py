import importlib.util
import sys
import tempfile
import textwrap
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CODEGEN = ROOT / "tools" / "codegen"


def load_codegen():
    sys.path.insert(0, str(CODEGEN))
    spec = importlib.util.spec_from_file_location("generate_reflection", CODEGEN / "generate_reflection.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


gr = load_codegen()


def parse_classes(source, dir_name="test"):
    """Runs the real header scan on `source` and returns the ClassDesc list."""
    with tempfile.TemporaryDirectory() as tmp:
        header = Path(tmp) / "sample.h"
        header.write_text(textwrap.dedent(source), encoding="utf-8")
        registry = gr.build_registry(Path(tmp), [])
        return gr.process_header(header, Path(tmp), registry, dir_name)


class SplitTopLevel(unittest.TestCase):
    def test_splits_on_depth_zero_commas(self):
        self.assertEqual(gr._split_top_level("a, b, c"), ["a", "b", "c"])

    def test_keeps_commas_inside_parentheses(self):
        self.assertEqual(gr._split_top_level("get(public, ref), set"), ["get(public, ref)", "set"])

    def test_empty_input(self):
        self.assertEqual(gr._split_top_level(""), [])

    def test_trailing_comma_adds_nothing(self):
        self.assertEqual(gr._split_top_level("a,"), ["a"])


class FieldAttributes(unittest.TestCase):
    def test_bare_tokens(self):
        self.assertEqual(gr.parse_field_attributes("[[get, set]]"), {"get": None, "set": None})

    def test_arguments_are_kept_raw(self):
        attrs = gr.parse_field_attributes("[[get(public, ref), set(protected)]]")
        self.assertEqual(attrs, {"get": "public, ref", "set": "protected"})

    def test_several_groups_merge(self):
        attrs = gr.parse_field_attributes("[[get]] [[name(alias)]]")
        self.assertEqual(attrs, {"get": None, "name": "alias"})

    def test_no_attributes(self):
        self.assertEqual(gr.parse_field_attributes("int x;"), {})


class BlankCommentsAndLiterals(unittest.TestCase):
    def test_length_and_newlines_preserved(self):
        text = 'int a; // FCLASS()\nchar* s = "FSTRUCT()";\n/* FCLASS()\n */ int b;'
        blanked = gr.blank_comments_and_literals(text)
        self.assertEqual(len(blanked), len(text))
        self.assertEqual(blanked.count("\n"), text.count("\n"))
        self.assertNotIn("FCLASS", blanked)
        self.assertNotIn("FSTRUCT", blanked)

    def test_keep_literals_keeps_string_bodies_but_not_comments(self):
        text = 'f("keep"); // drop'
        blanked = gr.blank_comments_and_literals(text, keep_literals=True)
        self.assertIn('"keep"', blanked)
        self.assertNotIn("drop", blanked)

    def test_code_is_untouched(self):
        text = "int value = 3;"
        self.assertEqual(gr.blank_comments_and_literals(text), text)


class DefaultArguments(unittest.TestCase):
    def defaults(self, decl):
        # The scanner passes comma-safe text (literals blanked) plus the same text with literals kept.
        blanked = gr.blank_comments_and_literals(decl)
        literal = gr.blank_comments_and_literals(decl, keep_literals=True)
        return gr.parse_default_arguments(blanked, literal, decl.index("("))

    def test_no_defaults(self):
        self.assertEqual(self.defaults("void f(int a, int b)"), [])

    def test_trailing_defaults(self):
        self.assertEqual(self.defaults("void f(int a, int b = 3, bool c = true)"), ["3", "true"])

    def test_string_and_char_literals(self):
        self.assertEqual(self.defaults("void f(std::string_view s = \"x,y\", char c = ',')"), ['"x,y"', "','"])

    def test_braced_default(self):
        self.assertEqual(self.defaults("void f(Vector3 v = {})"), ["{}"])

    def test_nested_parentheses(self):
        self.assertEqual(self.defaults("void f(int a = g(1, 2))"), ["g(1, 2)"])

    def test_template_parameter_comma_is_not_a_split(self):
        self.assertEqual(self.defaults("void f(std::map<int, int> m = {})"), ["{}"])


class FindClassBodies(unittest.TestCase):
    def test_finds_class_struct_and_base(self):
        text = "class A : public B { int x; }; struct C { };"
        found = list(gr.find_class_bodies(text))
        self.assertEqual([(f[0], f[1], f[2]) for f in found], [("A", "B", "class"), ("C", "", "struct")])

    def test_nested_class_is_not_yielded_separately(self):
        text = "class Outer { class Inner { }; };"
        self.assertEqual([f[0] for f in gr.find_class_bodies(text)], ["Outer"])

    def test_forward_declaration_is_ignored(self):
        self.assertEqual([f[0] for f in gr.find_class_bodies("class Fwd; class Real { };")], ["Real"])


class ScanOccurrences(unittest.TestCase):
    def test_finds_macros_with_arguments(self):
        text = gr.blank_comments_and_literals("class A { FCLASS(singleton); };\nstruct B { FSTRUCT(); };")
        occ = gr.scan_fclass_occurrences(text)
        self.assertEqual([(o[2], o[3]) for o in occ], [("singleton", "FCLASS"), ("", "FSTRUCT")])

    def test_define_lines_are_skipped(self):
        self.assertEqual(gr.scan_fclass_occurrences("#define FCLASS(x) x\n"), [])

    def test_comment_mentions_are_blanked_first(self):
        text = gr.blank_comments_and_literals("// FCLASS()\nclass A { };")
        self.assertEqual(gr.scan_fclass_occurrences(text), [])


class BuildClass(unittest.TestCase):
    def test_properties_from_attributes(self):
        classes = parse_classes("""
            class A : public Reflected {
                FCLASS();
                [[get(public), set(protected)]] int _count = 0;
                [[name(alias), get, set]] float _renamed;
                [[get]] bool _flag;
                int unreflected;
            };
        """)
        self.assertEqual(len(classes), 1)
        props = {p.prop_name: p for p in classes[0].properties}
        self.assertEqual(set(props), {"count", "alias", "flag"})
        self.assertEqual(props["count"].getter_kind, "field")
        self.assertEqual(props["count"].setter_access, "protected")
        self.assertEqual(props["flag"].setter_kind, "none")

    def test_methods_defaults_and_static(self):
        classes = parse_classes("""
            class A : public Reflected {
                FCLASS();
            public:
                [[method]] int f(int a, int b = 3, char c = ',') const;
                [[method(renamed)]] static int g(int a = 1);
                int not_reflected();
            };
        """)
        methods = {m.name: m for m in classes[0].methods}
        self.assertEqual(set(methods), {"f", "g"})
        self.assertEqual(methods["f"].defaults, ["3", "','"])
        self.assertEqual(methods["g"].bind_name, "renamed")
        self.assertTrue(methods["g"].is_static)
        self.assertFalse(methods["f"].is_static)

    def test_modifiers_are_recorded(self):
        classes = parse_classes("""
            class A : public Reflected { FCLASS(singleton); };
            class B : public Reflected { FCLASS(abstract); };
            struct C { FSTRUCT(); };
        """)
        by_name = {c.name: c for c in classes}
        self.assertEqual(by_name["A"].modifiers, {"singleton"})
        self.assertEqual(by_name["B"].modifiers, {"abstract"})
        self.assertTrue(by_name["C"].is_value_type)
        self.assertFalse(by_name["A"].is_value_type)

    def test_novtable_marks_value_type(self):
        classes = parse_classes("class A { FCLASS(novtable); };")
        self.assertTrue(classes[0].is_value_type)

    def test_unknown_modifier_is_rejected(self):
        with self.assertRaises(Exception):
            parse_classes("class A : public Reflected { FCLASS(nonsense); };")

    def test_parent_is_first_base(self):
        classes = parse_classes("class A : public Reflected, public Other { FCLASS(); };")
        self.assertEqual(classes[0].parent, "Reflected")

    def test_header_without_macros_yields_nothing(self):
        self.assertEqual(parse_classes("class Plain { int x; };"), [])


class Hierarchy(unittest.TestCase):
    def test_topological_sort_puts_parents_first(self):
        classes = parse_classes("""
            class C : public B { FCLASS(); };
            class B : public A { FCLASS(); };
            class A : public Reflected { FCLASS(); };
        """)
        order = [c.name for c in gr.topological_sort(classes)]
        self.assertLess(order.index("A"), order.index("B"))
        self.assertLess(order.index("B"), order.index("C"))

    def test_value_type_cannot_be_derived_from(self):
        classes = parse_classes("""
            struct V { FSTRUCT(); };
            struct W : public V { FSTRUCT(); };
        """)
        with self.assertRaises(gr.ParseError):
            gr.validate_hierarchy(classes)

    def test_value_and_reflected_cannot_share_a_chain(self):
        classes = parse_classes("""
            class P : public Reflected { FCLASS(); };
            struct V : public P { FSTRUCT(); };
        """)
        with self.assertRaises(gr.ParseError):
            gr.validate_hierarchy(classes)

    def test_valid_hierarchy_passes(self):
        classes = parse_classes("""
            class P : public Reflected { FCLASS(); };
            class Q : public P { FCLASS(); };
        """)
        gr.validate_hierarchy(classes)


class GeneratedOutput(unittest.TestCase):
    def generate(self, source):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            directory = root / "sample"
            directory.mkdir()
            (directory / "sample.cppm").write_text("export module feather.sample;\n", encoding="utf-8")
            (directory / "types.h").write_text(textwrap.dedent(source), encoding="utf-8")
            gr.process_source_dir(directory, "sample", root, [])
            return {p.name: p.read_text(encoding="utf-8") for p in directory.iterdir()}

    def test_writes_gen_header_and_register_partition(self):
        files = self.generate("""
            class A : public Reflected {
                FCLASS();
                [[get, set]] int _count = 0;
                [[method]] int f(int a = 2) const;
            };
        """)
        self.assertIn("types.gen.h", files)
        self.assertIn("register_sample_types.gen.cppm", files)
        self.assertIn("register_sample_types.gen.cpp", files)
        self.assertIn("register_sample_types", files["register_sample_types.gen.cppm"])
        self.assertIn("count", files["register_sample_types.gen.cppm"])

    def test_second_run_changes_nothing(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            directory = root / "sample"
            directory.mkdir()
            (directory / "sample.cppm").write_text("export module feather.sample;\n", encoding="utf-8")
            (directory / "types.h").write_text("class A : public Reflected { FCLASS(); };", encoding="utf-8")
            self.assertGreater(gr.process_source_dir(directory, "sample", root, []), 0)
            self.assertEqual(gr.process_source_dir(directory, "sample", root, []), 0)


if __name__ == "__main__":
    unittest.main()
