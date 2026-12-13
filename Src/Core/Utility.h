#if !defined(AG_UTILITY_H)
#define AG_UTILITY_H

#define AG_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

#define AG_KILOBYTES(count) ((count) * 1024ULL)
#define AG_MEGABYTES(count) (AG_KILOBYTES(count) * 1024ULL)
#define AG_GIGABYTES(count) (AG_MEGABYTES(count) * 1024ULL)
#define AG_TERABYTES(count) (AG_GIGABYTES(count) * 1024ULL)

#define AG_ASSERT(condition)                                                                       \
	if(!(condition))                                                                               \
	{                                                                                              \
		*((int*)0) = 0;                                                                            \
	}

#endif