// SPDX-License-Identifier: GPL-2.0

// Very basic set of instructions allowing to navigate through the disassembly
static struct ins tachyum__instructions[] = {
	{ .name = "stl",	.ops = &mov_ops,  },
	{ .name = "stw",	.ops = &mov_ops,  },
	{ .name = "ldl",	.ops = &mov_ops,  },
	{ .name = "ldw",	.ops = &mov_ops,  },
	{ .name = "add",	.ops = &mov_ops,  },
	{ .name = "jsr",	.ops = &call_ops, },
	{ .name = "jmp",	.ops = &jump_ops, },
	{ .name = "beq",	.ops = &jump_ops, },
	{ .name = "blt",	.ops = &jump_ops, },
	{ .name = "ret",	.ops = &ret_ops,  },
	{ .name = "nop",	.ops = &nop_ops,  },
};

static int tachyum__annotate_init(struct arch *arch, char *cpuid __maybe_unused)
{
	int err = 0;

	if (arch->initialized)
		return 0;

	arch->initialized = true;
	return err;
}
