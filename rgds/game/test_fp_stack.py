import unittest

from fp_stack import transform


PUSH = "    fpush(c, (double)MF32((uint32_t)(eax)));\n"
MUL = "    ST(0) = ST(0) * (double)MF32((uint32_t)(edx + 0x4u));\n"
ADD = "    ST(1) = ST(1) + ST(0); fpop(c);\n"
STORE = "    MF32((uint32_t)(ecx)) = (float)ST(0); fpop(c);\n"


class StackTest(unittest.TestCase):
    def test_balanced(self):
        src = PUSH + MUL + PUSH + MUL + ADD + STORE
        out = transform(src)
        self.assertIn("fp_1 = fp_1 + fp_2;", out)
        for n in (1, 2):
            self.assertIn(f"c->st[(c->top - {n}u) & 7] = fp_{n};", out)
        self.assertNotIn("fpush(", out)
        self.assertEqual(transform(out), out)
        self.assertEqual(transform(src + PUSH), out + PUSH)

    def test_top_is_read_before_push(self):
        src = PUSH + "    fpush(c, ST(0));\n" + ADD + STORE
        self.assertIn("fp_2 = fp_1;", transform(src))

    def test_boundaries(self):
        for line in ("L_1:", "    goto L_1;", "    invoke(c);",
                     "    ST(0) = ST(0) * ST(1);", "    fpush(c, ST(1));",
                     "    c->top = 2;", "    ST(0) = ST(0) + read();"):
            src = PUSH + MUL + line + "\n" + MUL + STORE
            with self.subTest(line=line):
                self.assertEqual(transform(src), src)

    def test_stack_limit(self):
        # A ninth push wraps around the eight-register x87 stack. A
        # self-contained suffix may still be folded, but never the ninth slot.
        src = PUSH * 9 + ADD * 8 + STORE
        out = transform(src)
        self.assertNotIn("fp_9", out)
        self.assertTrue(out.startswith(PUSH))


if __name__ == "__main__":
    unittest.main()
