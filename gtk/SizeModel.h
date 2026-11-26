/*
 * EasyPaint for GTK - a simple bitmap graphics editor
 * Copyright (c) 2012 EasyPaint <https://github.com/Gr1N/EasyPaint>
 * Distributed under the terms of the MIT License.
 *
 * The arithmetic of the New/Image/Canvas size dialog, without any widgets.
 */
#ifndef SIZE_MODEL_H
#define SIZE_MODEL_H

#include <algorithm>

#include "Compat.h"


class SizeModel {
public:
								SizeModel(int32 originalWidth,
									int32 originalHeight);

	int32						OriginalWidth() const
									{ return fOriginalWidth; }
	int32						OriginalHeight() const
									{ return fOriginalHeight; }
	int32						Width() const { return fWidth; }
	int32						Height() const { return fHeight; }
	int32						WidthPercent() const { return fWidthPercent; }
	int32						HeightPercent() const { return fHeightPercent; }
	bool						UsePercent() const { return fUsePercent; }
	bool						KeepAspect() const { return fKeepAspect; }

	void						SetUsePercent(bool percent);
	void						SetKeepAspect(bool keep);
	void						SetWidth(int32 width);
	void						SetHeight(int32 height);
	void						SetWidthPercent(int32 percent);
	void						SetHeightPercent(int32 percent);

private:
	void						_SizeFromPercent();

	int32						fOriginalWidth;
	int32						fOriginalHeight;
	int32						fWidth;
	int32						fHeight;
	int32						fWidthPercent;
	int32						fHeightPercent;
	bool						fUsePercent;
	bool						fKeepAspect;
};


inline
SizeModel::SizeModel(int32 originalWidth, int32 originalHeight)
	:
	fOriginalWidth(std::max((int32)1, originalWidth)),
	fOriginalHeight(std::max((int32)1, originalHeight)),
	fWidth(fOriginalWidth),
	fHeight(fOriginalHeight),
	fWidthPercent(100),
	fHeightPercent(100),
	fUsePercent(false),
	fKeepAspect(false)
{
}


inline void
SizeModel::SetUsePercent(bool percent)
{
	fUsePercent = percent;
	if (percent) {
		fWidthPercent = std::max((int32)1, fWidth * 100 / fOriginalWidth);
		fHeightPercent = std::max((int32)1, fHeight * 100 / fOriginalHeight);
		if (fKeepAspect)
			fHeightPercent = fWidthPercent;
	} else
		_SizeFromPercent();
}


inline void
SizeModel::SetKeepAspect(bool keep)
{
	fKeepAspect = keep;
	if (keep) {
		if (fUsePercent)
			SetWidthPercent(fWidthPercent);
		else
			SetWidth(fWidth);
	}
}


inline void
SizeModel::SetWidth(int32 width)
{
	fWidth = std::max((int32)1, width);
	if (fKeepAspect)
		fHeight = std::max((int32)1,
			(int32)((int64)fOriginalHeight * fWidth / fOriginalWidth));
	fWidthPercent = std::max((int32)1, fWidth * 100 / fOriginalWidth);
	fHeightPercent = std::max((int32)1, fHeight * 100 / fOriginalHeight);
}


inline void
SizeModel::SetHeight(int32 height)
{
	fHeight = std::max((int32)1, height);
	if (fKeepAspect)
		fWidth = std::max((int32)1,
			(int32)((int64)fOriginalWidth * fHeight / fOriginalHeight));
	fWidthPercent = std::max((int32)1, fWidth * 100 / fOriginalWidth);
	fHeightPercent = std::max((int32)1, fHeight * 100 / fOriginalHeight);
}


inline void
SizeModel::SetWidthPercent(int32 percent)
{
	fWidthPercent = std::max((int32)1, percent);
	if (fKeepAspect)
		fHeightPercent = fWidthPercent;
	_SizeFromPercent();
}


inline void
SizeModel::SetHeightPercent(int32 percent)
{
	fHeightPercent = std::max((int32)1, percent);
	if (fKeepAspect)
		fWidthPercent = fHeightPercent;
	_SizeFromPercent();
}


inline void
SizeModel::_SizeFromPercent()
{
	fWidth = std::max((int32)1,
		(int32)((int64)fOriginalWidth * fWidthPercent / 100));
	fHeight = std::max((int32)1,
		(int32)((int64)fOriginalHeight * fHeightPercent / 100));
}

#endif	// SIZE_MODEL_H
