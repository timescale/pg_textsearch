/*
 * Copyright (c) 2025-2026 Tiger Data, Inc.
 * Licensed under the PostgreSQL License. See LICENSE for details.
 */
#include <postgres.h>

#include "../../src/scoring/bmw.c"
#include "../../src/segment/fieldnorm.c"
#undef printf

static float4
reference_score(
		float4 idf,
		int32  tf,
		int32  length,
		float4 k1,
		float4 b,
		float4 average)
{
	float4 norm		  = 1.0f - b + b * ((float4)length / average);
	float4 saturation = ((float4)tf * (k1 + 1.0f)) / ((float4)tf + k1 * norm);

	return idf * saturation;
}

int
main(void)
{
	const float4   k1_values[]	 = {0.8f, 1.2f, 2.1f};
	const float4   b_values[]	 = {0.0f, 0.75f, 1.0f};
	const float4   averages[]	 = {1.0f, 7.0f, 1000.0f};
	const float8   weights[]	 = {0.5, 2.25};
	const uint32   frequencies[] = {1, 4, 31, 1000};
	TpBlockPosting postings[2]	 = {0};
	TpTermState	   states[2]	 = {0};
	TpTermState	  *terms[]		 = {&states[0], &states[1]};
	float4		   norms[2][lengthof(FIELDNORM_DECODE_TABLE)];
	/* Keep the reference runtime-evaluated under FMA and LTO. */
	float4 (*volatile reference)(
			float4, int32, int32, float4, float4, float4) = reference_score;

	for (int i = 0; i < 2; i++)
	{
		states[i].found				  = true;
		states[i].idf				  = i == 0 ? 1.23f : 0.41f;
		states[i].query_freq		  = i == 0 ? 1 : 3;
		states[i].weight			  = 1.0;
		states[i].len_norms			  = norms[i];
		states[i].cur_doc_id		  = 42;
		states[i].iter.block_postings = &postings[i];
	}

	for (int k = 0; k < (int)lengthof(k1_values); k++)
		for (int b = 0; b < (int)lengthof(b_values); b++)
			for (int a0 = 0; a0 < (int)lengthof(averages); a0++)
				for (int a1 = 0; a1 < (int)lengthof(averages); a1++)
				{
					fill_len_norms(norms[0], b_values[b], averages[a0]);
					fill_len_norms(norms[1], b_values[b], averages[a1]);

					for (int n = 0; n < (int)lengthof(norms[0]); n++)
						for (int f = 0; f < (int)lengthof(frequencies); f++)
						{
							float4 expected = 0.0f;
							float4 actual;
							float4 term_scores[2];
							float8 weighted_expected = 0.0;
							float8 weighted_actual;

							for (int i = 0; i < 2; i++)
							{
								float4 term_score;

								postings[i].fieldnorm =
										(uint8)(i == 0 ? n : 255 - n);
								postings[i].frequency = frequencies[f];
								term_score =
										reference(
												states[i].idf,
												postings[i].frequency,
												(int32)decode_fieldnorm(
														postings[i].fieldnorm),
												k1_values[k],
												b_values[b],
												averages[i == 0 ? a0 : a1]) *
										states[i].query_freq;
								term_scores[i] = term_score;
								expected += term_score;
							}
							actual = (float4)score_pivot_document(
									terms, 2, 42, k1_values[k], true);
							if (memcmp(&actual, &expected, sizeof(actual)) !=
								0)
							{
								printf("k1=%a b=%a averages=(%a,%a) norm=%d "
									   "tf=%u: actual=%a expected=%a\n",
									   (double)k1_values[k],
									   (double)b_values[b],
									   (double)averages[a0],
									   (double)averages[a1],
									   n,
									   frequencies[f],
									   (double)actual,
									   (double)expected);
								return 1;
							}

							for (int i = 0; i < 2; i++)
							{
								states[i].weight = weights[i];
								weighted_expected += (float8)term_scores[i] *
													 weights[i];
							}
							weighted_actual = score_pivot_document(
									terms, 2, 42, k1_values[k], false);
							if (memcmp(&weighted_actual,
									   &weighted_expected,
									   sizeof(weighted_actual)) != 0)
							{
								printf("weighted k1=%a b=%a "
									   "averages=(%a,%a) norm=%d tf=%u: "
									   "actual=%a expected=%a\n",
									   (double)k1_values[k],
									   (double)b_values[b],
									   (double)averages[a0],
									   (double)averages[a1],
									   n,
									   frequencies[f],
									   weighted_actual,
									   weighted_expected);
								return 1;
							}
							for (int i = 0; i < 2; i++)
								states[i].weight = 1.0;
						}
				}
	puts("BMW normalization traversal tests passed");
	return 0;
}
