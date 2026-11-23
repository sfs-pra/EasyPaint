/*
 * EasyPaint for GTK - the size dialog arithmetic test
 */
#include <stdio.h>

#include "SizeModel.h"

static int sFailures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, \
				#condition); \
			sFailures++; \
		} \
	} while (0)


int
main()
{
	{
		SizeModel model(400, 300);
		model.SetKeepAspect(true);
		model.SetWidth(200);
		CHECK(model.Height() == 150);
	}
	{
		SizeModel model(400, 300);
		model.SetKeepAspect(true);
		model.SetWidth(1);
		CHECK(model.Height() == 1);
	}
	{
		SizeModel model(400, 300);
		model.SetUsePercent(true);
		model.SetKeepAspect(true);
		model.SetWidthPercent(50);
		CHECK(model.Width() == 200);
		CHECK(model.Height() == 150);
		CHECK(model.HeightPercent() == 50);
	}
	{
		SizeModel model(400, 300);
		model.SetUsePercent(true);
		model.SetKeepAspect(false);
		model.SetHeightPercent(10);
		CHECK(model.Width() == 400);
		CHECK(model.Height() == 30);
	}
	{
		SizeModel model(400, 300);
		model.SetUsePercent(true);
		model.SetKeepAspect(false);
		model.SetWidthPercent(50);
		model.SetHeightPercent(10);
		CHECK(model.Width() == 200);
		CHECK(model.Height() == 30);
		model.SetKeepAspect(true);
		CHECK(model.Height() == 150);
	}

	if (sFailures == 0)
		printf("all size model tests passed\n");
	return sFailures == 0 ? 0 : 1;
}
