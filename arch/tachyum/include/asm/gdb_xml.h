/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef __TACHYUM_ASM_GDB_XML_H_
#define __TACHYUM_ASM_GDB_XML_H_

const char tachyum_gdb_stub_feature[64] =
			"PacketSize=800;qXfer:features:read+;";

static const char gdb_xfer_read_target[31] = "qXfer:features:read:target.xml:";


static const char gdb_xfer_read_core_xml[36] =
	"qXfer:features:read:tachyum-core.xml";
static const char gdb_xfer_read_fpu_xml[35] =
	"qXfer:features:read:tachyum-fpu.xml";
static const char gdb_xfer_read_spr_xml[35] =
	"qXfer:features:read:tachyum-spr.xml";

static const char tachyum_gdb_stub_target_desc[256] =
"l<?xml version=\"1.0\"?>"
"<!DOCTYPE target SYSTEM \"gdb-target.dtd\">"
"<target>"
"<xi:include href=\"tachyum-core.xml\"/>"
"<xi:include href=\"tachyum-fpu.xml\"/>"
"<xi:include href=\"tachyum-spr.xml\"/>"
"</target>";

static const char tachyum_gdb_stub_core_xml[4096] =
"l<?xml version=\"1.0\"?>"
"<!DOCTYPE feature SYSTEM \"gdb-target.dtd\">"
"<feature name=\"org.gnu.gdb.tachyum.core\">"
"<reg name=\"sp\" bitsize=\"64\" type=\"data_ptr\" regnum=\"0\"/>"
"<reg name=\"r1\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r2\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r3\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r4\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r5\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r6\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r7\" bitsize=\"64\" type=\"data_ptr\"/>"
"<reg name=\"r8\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r9\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r10\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r11\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r12\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r13\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r14\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"ra\" bitsize=\"64\" type=\"code_ptr\"/>"
"<reg name=\"r16\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r17\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r18\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r19\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r20\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r21\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r22\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r23\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r24\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r25\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r26\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r27\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r28\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r29\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r30\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"r31\" bitsize=\"64\" type=\"uint64\"/>"
"</feature>";

static const char tachyum_gdb_stub_fpu_xml[4096] =
"l<?xml version=\"1.0\"?>"
"<!DOCTYPE feature SYSTEM \"gdb-target.dtd\">"
"<feature name=\"org.gnu.gdb.tachyum.fpu\">"
"<vector id=\"v16d\" type=\"ieee_double\" count=\"16\"/>"
"<vector id=\"v32f\" type=\"ieee_float\" count=\"32\"/>"
"<vector id=\"v16u64\" type=\"uint64\" count=\"16\"/>"
"<union id=\"vec1024\">"
"  <field name=\"v16_double\" type=\"v16d\"/>"
"  <field name=\"v32_float\" type=\"v32f\"/>"
"  <field name=\"v16_uint64\" type=\"v16u64\"/>"
"</union>"
"<reg name=\"v0\" bitsize=\"1024\" type=\"vec1024\" regnum=\"32\"/>"
"<reg name=\"v1\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v2\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v3\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v4\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v5\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v6\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v7\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v8\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v9\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v10\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v11\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v12\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v13\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v14\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v15\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v16\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v17\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v18\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v19\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v20\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v21\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v22\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v23\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v24\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v25\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v26\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v27\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v28\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v29\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v30\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"v31\" bitsize=\"1024\" type=\"vec1024\"/>"
"<reg name=\"p0\" bitsize=\"128\" type=\"uint128\" regnum=\"64\"/>"
"<reg name=\"p1\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p2\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p3\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p4\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p5\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p6\" bitsize=\"128\" type=\"uint128\"/>"
"<reg name=\"p7\" bitsize=\"128\" type=\"uint128\"/>"
"</feature>";

static const char tachyum_gdb_stub_spr_xml[1024] =
"l<?xml version=\"1.0\"?>"
"<!DOCTYPE feature SYSTEM \"gdb-target.dtd\">"
"<feature name=\"org.gnu.gdb.tachyum.spr\">"
"<reg name=\"pc\" bitsize=\"64\" type=\"code_ptr\" regnum=\"72\"/>"
"<reg name=\"kcsr\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"rsp\" bitsize=\"64\" type=\"data_ptr\"/>"
"<reg name=\"kifa\" bitsize=\"64\" type=\"uint64\"/>"
"<reg name=\"kisr\" bitsize=\"64\" type=\"uint64\"/>"
"</feature>";


#endif /* __TACHYUM_ASM_GDB_XML_H_ */
