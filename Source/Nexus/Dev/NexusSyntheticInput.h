// NEXUS: Beyond the Future

#pragma once

#include "CoreMinimal.h"

/**
 *  Marks input that a QA driver injects (the UI flow driver, the gameplay QA). The UI flow's watcher records any other
 *  key press or click that reaches the game as real input from the desktop; without this mark it also counted the
 *  gameplay QA's E presses (ADR-023).
 */
namespace NexusDev
{
	inline int32& SyntheticInputDepth()
	{
		static int32 Depth = 0;
		return Depth;
	}

	/** In scope while a driver sends a key or click */
	struct FSyntheticInputScope
	{
		FSyntheticInputScope() { ++SyntheticInputDepth(); }
		~FSyntheticInputScope() { --SyntheticInputDepth(); }
		FSyntheticInputScope(const FSyntheticInputScope&) = delete;
		FSyntheticInputScope& operator=(const FSyntheticInputScope&) = delete;
	};

	inline bool IsSendingSyntheticInput()
	{
		return SyntheticInputDepth() > 0;
	}
}
