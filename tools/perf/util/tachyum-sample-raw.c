// SPDX-License-Identifier: GPL-2.0-only

#include <unistd.h>
#include <stdio.h>
#include <string.h>

#include "../../arch/tachyum/include/uapi/asm/cpu_registers.h"
#include "evlist.h"
#include "sample-raw.h"
#include "util/sample.h"

void evlist__tachyum_sample_raw(struct evlist *evlist, union perf_event *event,
			    struct perf_sample *sample)
{
	struct evsel *evsel;
	uint8_t *data;

	if (event->header.type != PERF_RECORD_SAMPLE || !sample->raw_size)
		return;

	evsel = evlist__event2evsel(evlist, event);
	if (!evsel)
		return;

	data = sample->raw_data;

	#define PRINTATTR(reg, field) \
		do { \
			printf(#field "=%ld ", TACHYUM_ ## reg ## _ ## field ## _EXTR(value)); \
			value ^= TACHYUM_ ## reg ## _ ## field ## _DEPS(TACHYUM_ ## reg ## _ ## field ## _EXTR(value)); \
		} while (0);

	#define PRINTCNTR(reg, field) \
		do { \
			printf(#field "=%ld ", TACHYUM_ ## reg ## _ ## field ## _EXTR(value) << 8); \
			value ^= TACHYUM_ ## reg ## _ ## field ## _DEPS(TACHYUM_ ## reg ## _ ## field ## _EXTR(value)); \
		} while (0);

	// raw_size is aligned to 4 bytes, process 16 byte long chunks
	for (int i = 0; i < (int)sample->raw_size-15; i += 16) {
		if (strcmp((char *)data+i, "kipufcr") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Fetch Profiling Control Register KIPU_FCR = 0x%016lx\n", value);
			printf("  - ");
			PRINTCNTR(KIPU_FCR, MAXCNT);
			PRINTATTR(KIPU_FCR, FE);
			PRINTATTR(KIPU_FCR, RNDE);
			PRINTATTR(KIPU_FCR, CNTMC);
			PRINTATTR(KIPU_FCR, L3MO);
			PRINTATTR(KIPU_FCR, LVL);
			printf("\n");
			if (value)
				printf("  - dirty: 0x%lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipufsr") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Fetch Profiling Status Register KIPU_FSR = 0x%016lx\n", value);
			printf("  - ");
			PRINTCNTR(KIPU_FSR, CNT);
			PRINTATTR(KIPU_FSR, LAT);
			PRINTATTR(KIPU_FSR, FV);
			printf("\n  - ");
			PRINTATTR(KIPU_FSR, FC);
			PRINTATTR(KIPU_FSR, PAV);
			PRINTATTR(KIPU_FSR, PGSZ);
			PRINTATTR(KIPU_FSR, NIPM);
			PRINTATTR(KIPU_FSR, TLBM);
			PRINTATTR(KIPU_FSR, ITLBM);
			PRINTATTR(KIPU_FSR, MTLM);
			PRINTATTR(KIPU_FSR, L3M);
			PRINTATTR(KIPU_FSR, L2M);
			PRINTATTR(KIPU_FSR, ICM);
			PRINTATTR(KIPU_FSR, MOPCM);
			printf("\n");
			if (value)
				printf("  - dirty: 0x%lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipufva") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Fetch Virtual Address KIPU_FVA = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipufpa") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Fetch Physical Address KIPU_FPA = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipuecr") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Profiling Control Register KIPU_ECR = 0x%016lx\n", value);
			printf("  - ");
			PRINTCNTR(KIPU_ECR, MAXCNT);
			PRINTATTR(KIPU_ECR, EE);
			PRINTATTR(KIPU_ECR, FE);
			PRINTATTR(KIPU_ECR, LD);
			PRINTATTR(KIPU_ECR, ST);
			PRINTATTR(KIPU_ECR, L3MO);
			PRINTATTR(KIPU_ECR, BRC);
			PRINTATTR(KIPU_ECR, BRI);
			PRINTATTR(KIPU_ECR, BRD);
			PRINTATTR(KIPU_ECR, CNTMC);
			PRINTATTR(KIPU_ECR, LVL);
			printf("\n");
			if (value)
				printf("  - dirty: 0x%lx\n", value);

			continue;
		}

		if (strcmp((char *)data+i, "kipuesr") == 0) {
			u64 value, value_br;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Profiling Status Register KIPU_ESR = 0x%016lx\n", value);
			printf("  - ");
			PRINTATTR(KIPU_ESR, EV);
			value_br = TACHYUM_KIPU_ESR_BR_EXTR(value);
			PRINTATTR(KIPU_ESR, BR);

			switch (value_br) {
				case 0: printf("(invalid) "); break;
				case 1: printf("(cond) "); break;
				case 2: printf("(jmp) "); break;
				case 3: printf("(jsr) "); break;
				case 4: printf("(ret) "); break;
				case 5: printf("(reserved) "); break;
				case 6: printf("(ijmp) "); break;
				case 7: printf("(ijsr) "); break;
				default: printf("(invalid) "); break;
			}

			PRINTATTR(KIPU_ESR, BM);
			PRINTATTR(KIPU_ESR, BT);
			PRINTCNTR(KIPU_ESR, CNT);
			printf("\n");
			if (value)
				printf("  - dirty: 0x%lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipuems") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Profiling Memory Instruction Status Register (KIPU EMSR) = 0x%016lx\n", value);
			printf("  - ");
			PRINTATTR(KIPU_EMSR, VAV);
			PRINTATTR(KIPU_EMSR, PAV);
			PRINTATTR(KIPU_EMSR, LD);
			PRINTATTR(KIPU_EMSR, ST);
			PRINTATTR(KIPU_EMSR, ATO);
			PRINTATTR(KIPU_EMSR, UNC);
			PRINTATTR(KIPU_EMSR, WC);
			PRINTATTR(KIPU_EMSR, UNA);
			PRINTATTR(KIPU_EMSR, PCR);

			printf("\n  - ");
			PRINTATTR(KIPU_EMSR, PGSZ);
			PRINTATTR(KIPU_EMSR, TLBM);
			PRINTATTR(KIPU_EMSR, DTLBM);
			PRINTATTR(KIPU_EMSR, DCM);
			PRINTATTR(KIPU_EMSR, L2M);
			PRINTATTR(KIPU_EMSR, L3M);
			PRINTATTR(KIPU_EMSR, RDAHM);
			PRINTATTR(KIPU_EMSR, LAT);
			printf("\n");
			if (value)
				printf("  - dirty: 0x%lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipueva") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Virtual Address Register (KIPU EVA) = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipudva") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Data Virtual Address Register (KIPU DVA) = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipudpa") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Data Physical Address Register (KIPU DPA) = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "kipubrt") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Execution Branch Target Address Register (KIPU BRT) = 0x%016lx\n", value);
			continue;
		}

		if (strcmp((char *)data+i, "pc") == 0) {
			u64 value;

			memcpy(&value, data + i + sizeof(u64), sizeof(u64));
			printf("Saved program counter = 0x%016lx\n", value);
			continue;
		}

		printf("Wrong tachyum token in raw data at offset %d\n", i);
	}

	#undef PRINTATTR
	#undef PRINTCNTR
}
