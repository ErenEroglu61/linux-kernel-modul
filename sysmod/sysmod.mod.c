#include <linux/module.h>
#include <linux/export-internal.h>
#include <linux/compiler.h>

MODULE_INFO(name, KBUILD_MODNAME);

__visible struct module __this_module
__section(".gnu.linkonce.this_module") = {
	.name = KBUILD_MODNAME,
	.init = init_module,
#ifdef CONFIG_MODULE_UNLOAD
	.exit = cleanup_module,
#endif
	.arch = MODULE_ARCH_INIT,
};



static const struct modversion_info ____versions[]
__used __section("__versions") = {
	{ 0xbd03ed67, "__ref_stack_chk_guard" },
	{ 0x092a35a2, "_copy_from_user" },
	{ 0xd272d446, "__stack_chk_fail" },
	{ 0xd3fae937, "kern_path" },
	{ 0x4cdb3c35, "vfs_getattr" },
	{ 0x37a528a5, "path_put" },
	{ 0x092a35a2, "_copy_to_user" },
	{ 0x14944d3c, "misc_deregister" },
	{ 0xd272d446, "__fentry__" },
	{ 0x0a885753, "misc_register" },
	{ 0xe8213e80, "_printk" },
	{ 0xd272d446, "__x86_return_thunk" },
	{ 0x64cdbc79, "module_layout" },
};

static const u32 ____version_ext_crcs[]
__used __section("__version_ext_crcs") = {
	0xbd03ed67,
	0x092a35a2,
	0xd272d446,
	0xd3fae937,
	0x4cdb3c35,
	0x37a528a5,
	0x092a35a2,
	0x14944d3c,
	0xd272d446,
	0x0a885753,
	0xe8213e80,
	0xd272d446,
	0x64cdbc79,
};
static const char ____version_ext_names[]
__used __section("__version_ext_names") =
	"__ref_stack_chk_guard\0"
	"_copy_from_user\0"
	"__stack_chk_fail\0"
	"kern_path\0"
	"vfs_getattr\0"
	"path_put\0"
	"_copy_to_user\0"
	"misc_deregister\0"
	"__fentry__\0"
	"misc_register\0"
	"_printk\0"
	"__x86_return_thunk\0"
	"module_layout\0"
;

MODULE_INFO(depends, "");


MODULE_INFO(srcversion, "84676E2CDBDB1F3F152CB5B");
