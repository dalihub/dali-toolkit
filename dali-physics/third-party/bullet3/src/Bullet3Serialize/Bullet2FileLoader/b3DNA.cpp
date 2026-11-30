/*
bParse
Copyright (c) 2006-2009 Charlie C & Erwin Coumans  http://gamekit.googlecode.com

This software is provided 'as-is', without any express or implied warranty.
In no event will the authors be held liable for any damages arising from the use of this software.
Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it freely,
subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not claim that you wrote the original software. If you use this software in a product, an acknowledgment in the product documentation would be appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.
*/
#include <limits.h>
#include <stdint.h>
#include <assert.h>

#include "b3DNA.h"
#include "b3Chunk.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <vector>

//this define will force traversal of structures, to check backward (and forward) compatibility
//#define TEST_BACKWARD_FORWARD_COMPATIBILITY

using namespace bParse;

// ----------------------------------------------------- //
bDNA::bDNA()
	: mPtrLen(0)
{
	// --
}

// ----------------------------------------------------- //
bDNA::~bDNA()
{
	// --
}

// ----------------------------------------------------- //
bool bDNA::lessThan(bDNA *file)
{
	return (m_Names.size() < file->m_Names.size());
}

// ----------------------------------------------------- //
char *bDNA::getName(int ind)
{
	assert(ind <= (int)m_Names.size());
	return m_Names[ind].m_name;
}

// ----------------------------------------------------- //
char *bDNA::getType(int ind)
{
	assert(ind <= (int)mTypes.size());
	return mTypes[ind];
}

// ----------------------------------------------------- //
short *bDNA::getStruct(int ind)
{
	assert(ind <= (int)mStructs.size());
	return mStructs[ind];
}

// ----------------------------------------------------- //
short bDNA::getLength(int ind)
{
	assert(ind <= (int)mTlens.size());
	return mTlens[ind];
}

// ----------------------------------------------------- //
int bDNA::getReverseType(short type)
{
	int *intPtr = mStructReverse.find(type);
	if (intPtr)
		return *intPtr;

	return -1;
}

// ----------------------------------------------------- //
int bDNA::getReverseType(const char *type)
{
	b3HashString key(type);
	int *valuePtr = mTypeLookup.find(key);
	if (valuePtr)
		return *valuePtr;

	return -1;
}

// ----------------------------------------------------- //
int bDNA::getNumStructs()
{
	return (int)mStructs.size();
}

// ----------------------------------------------------- //
bool bDNA::flagNotEqual(int dna_nr)
{
	assert(dna_nr <= (int)mCMPFlags.size());
	return mCMPFlags[dna_nr] == FDF_STRUCT_NEQU;
}

// ----------------------------------------------------- //
bool bDNA::flagEqual(int dna_nr)
{
	assert(dna_nr <= (int)mCMPFlags.size());
	int flag = mCMPFlags[dna_nr];
	return flag == FDF_STRUCT_EQU;
}

// ----------------------------------------------------- //
bool bDNA::flagNone(int dna_nr)
{
	assert(dna_nr <= (int)mCMPFlags.size());
	return mCMPFlags[dna_nr] == FDF_NONE;
}

// ----------------------------------------------------- //
int bDNA::getPointerSize()
{
	return mPtrLen;
}

// ----------------------------------------------------- //
void bDNA::initCmpFlags(bDNA *memDNA)
{
	mCMPFlags.resize(mStructs.size(), FDF_STRUCT_NEQU);
	for (int i = 0; i < mStructs.size(); ++i)
	{
		const short *file = mStructs[i];
		const int memoryIndex = memDNA->getReverseType(getType(file[0]));
		if (memoryIndex < 0)
		{
			mCMPFlags[i] = FDF_NONE;
			continue;
		}

		const short *memory = memDNA->getStruct(memoryIndex);
		if (file[1] != memory[1] || getLength(file[0]) != memDNA->getLength(memory[0]))
			continue;

		bool equal = true;
		for (int j = 0; j < file[1]; ++j)
		{
			const short *src = file + 2 + 2 * j;
			const short *dst = memory + 2 + 2 * j;
			if (strcmp(getName(src[1]), memDNA->getName(dst[1])) != 0 ||
				strcmp(getType(src[0]), memDNA->getType(dst[0])) != 0 ||
				getElementSize(src[0], src[1]) != memDNA->getElementSize(dst[0], dst[1]))
			{
				equal = false;
				break;
			}
		}
		if (equal)
			mCMPFlags[i] = FDF_STRUCT_EQU;
	}

	// Even with matching field widths, an embedded value can have a different layout.
	bool changed;
	do
	{
		changed = false;
		for (int i = 0; i < mStructs.size(); ++i)
		{
			if (!flagEqual(i))
				continue;
			const short *strc = mStructs[i];
			for (int j = 0; j < strc[1]; ++j)
			{
				const short *member = strc + 2 + 2 * j;
				const int nested = getReverseType(member[0]);
				if (nested != -1 && !m_Names[member[1]].m_isPointer && !flagEqual(nested))
				{
					mCMPFlags[i] = FDF_STRUCT_NEQU;
					changed = true;
					break;
				}
			}
		}
	} while (changed);
}

static bool readArrayDimensions(const char *name, int &first, int &second)
{
	first = second = 1;
	const char *bracket = strchr(name, '[');
	for (int *dimension : {&first, &second})
	{
		if (!bracket)
			break;
		int value = 0;
		const char *digit = bracket + 1;
		for (; *digit >= '0' && *digit <= '9'; ++digit)
		{
			if (value > (INT_MAX - (*digit - '0')) / 10)
				return false;
			value = value * 10 + (*digit - '0');
		}
		if (*digit != ']' || value == 0)
			return false;
		*dimension = value;
		bracket = strchr(digit + 1, '[');
	}
	return first <= INT_MAX / second;
}

// ----------------------------------------------------- //
bool bDNA::validateBuffer(const char *data, int len, bool swap)
{
	if (!data || len < 4)
		return false;

	const char *cursor = data;
	const char *end = data + len;
	auto takeTag = [&](const char *tag)
	{
		if (end - cursor < 4 || memcmp(cursor, tag, 4) != 0)
			return false;
		cursor += 4;
		return true;
	};
	auto takeCount = [&](int &value)
	{
		if (end - cursor < static_cast<int>(sizeof(int)))
			return false;
		memcpy(&value, cursor, sizeof(value));
		cursor += sizeof(value);
		if (swap)
			value = ChunkUtils::swapInt(value);
		return value >= 0;
	};
	auto takeStrings = [&](int count)
	{
		while (count-- > 0)
		{
			const char *terminator = static_cast<const char *>(memchr(cursor, 0, end - cursor));
			if (!terminator || terminator == cursor)
				return false;
			cursor = terminator + 1;
		}
		const auto padding = (4u - (reinterpret_cast<uintptr_t>(cursor) & 3u)) & 3u;
		if (padding > static_cast<uintptr_t>(end - cursor))
			return false;
		cursor += padding;
		return true;
	};
	auto takeShort = [&](short &value)
	{
		if (end - cursor < static_cast<int>(sizeof(short)))
			return false;
		memcpy(&value, cursor, sizeof(value));
		cursor += sizeof(value);
		if (swap)
			value = ChunkUtils::swapShort(value);
		return value >= 0;
	};

	if (!takeTag("SDNA") || !takeTag("NAME"))
		return false;
	int names, types, structures;
	if (!takeCount(names) || names == 0 || !takeStrings(names) ||
		!takeTag("TYPE") || !takeCount(types) || !takeStrings(types) || !takeTag("TLEN"))
		return false;
	for (int i = 0; i < types; ++i)
	{
		short typeSize;
		if (!takeShort(typeSize))
			return false;
	}
	if (types & 1)
	{
		if (end - cursor < 2)
			return false;
		cursor += 2;
	}
	if (!takeTag("STRC") || !takeCount(structures))
		return false;
	for (int i = 0; i < structures; ++i)
	{
		short type, count;
		if (!takeShort(type) || type >= types || !takeShort(count))
			return false;
		for (int j = 0; j < count; ++j)
		{
			short name;
			if (!takeShort(type) || type >= types || !takeShort(name) || name >= names)
				return false;
		}
	}
	return true;
}

void bDNA::init(char *data, int len, bool swap)
{
	if (!validateBuffer(data, len, swap))
		return;
	int *intPtr = 0;
	short *shtPtr = 0;
	char *cp = 0;
	int dataLen = 0;
	//long nr=0;
	intPtr = (int *)data;

	/*
		SDNA (4 bytes) (magic number)
		NAME (4 bytes)
		<nr> (4 bytes) amount of names (int)
		<string>
		<string>
	*/

	if (strncmp(data, "SDNA", 4) == 0)
	{
		// skip ++ NAME
		intPtr++;
		intPtr++;
	}

	// Parse names
	if (swap)
	{
		*intPtr = ChunkUtils::swapInt(*intPtr);
	}
	dataLen = *intPtr;
	intPtr++;

	cp = (char *)intPtr;
	int i;
	for (i = 0; i < dataLen; i++)
	{
		bNameInfo info;
		info.m_name = cp;
		info.m_isPointer = (info.m_name[0] == '*') || (info.m_name[1] == '*');
		if (!readArrayDimensions(info.m_name, info.m_dim0, info.m_dim1))
			return;
		m_Names.push_back(info);
		while (*cp) cp++;
		cp++;
	}

	cp = b3AlignPointer(cp, 4);

	/*
		TYPE (4 bytes)
		<nr> amount of types (int)
		<string>
		<string>
	*/

	intPtr = (int *)cp;
	assert(strncmp(cp, "TYPE", 4) == 0);
	intPtr++;

	if (swap)
	{
		*intPtr = ChunkUtils::swapInt(*intPtr);
	}
	dataLen = *intPtr;
	intPtr++;

	cp = (char *)intPtr;
	for (i = 0; i < dataLen; i++)
	{
		mTypes.push_back(cp);
		while (*cp) cp++;
		cp++;
	}

	cp = b3AlignPointer(cp, 4);

	/*
		TLEN (4 bytes)
		<len> (short) the lengths of types
		<len>
	*/

	// Parse type lens
	intPtr = (int *)cp;
	assert(strncmp(cp, "TLEN", 4) == 0);
	intPtr++;

	dataLen = (int)mTypes.size();

	shtPtr = (short *)intPtr;
	for (i = 0; i < dataLen; i++, shtPtr++)
	{
		if (swap)
			shtPtr[0] = ChunkUtils::swapShort(shtPtr[0]);
		mTlens.push_back(shtPtr[0]);
	}

	if (dataLen & 1) shtPtr++;

	/*
		STRC (4 bytes)
		<nr> amount of structs (int)
		<typenr>
		<nr_of_elems>
		<typenr>
		<namenr>
		<typenr>
		<namenr>
	*/

	intPtr = (int *)shtPtr;
	cp = (char *)intPtr;
	assert(strncmp(cp, "STRC", 4) == 0);
	intPtr++;

	if (swap)
	{
		*intPtr = ChunkUtils::swapInt(*intPtr);
	}
	dataLen = *intPtr;
	intPtr++;

	shtPtr = (short *)intPtr;
	for (i = 0; i < dataLen; i++)
	{
		mStructs.push_back(shtPtr);
		if (swap)
		{
			shtPtr[0] = ChunkUtils::swapShort(shtPtr[0]);
			shtPtr[1] = ChunkUtils::swapShort(shtPtr[1]);

			int len = shtPtr[1];
			shtPtr += 2;

			for (int a = 0; a < len; a++, shtPtr += 2)
			{
				shtPtr[0] = ChunkUtils::swapShort(shtPtr[0]);
				shtPtr[1] = ChunkUtils::swapShort(shtPtr[1]);
			}
		}
		else
			shtPtr += (2 * shtPtr[1]) + 2;
	}

	// build reverse lookups
	for (i = 0; i < (int)mStructs.size(); i++)
	{
		short *strc = mStructs.at(i);
		if (!mPtrLen && strcmp(mTypes[strc[0]], "ListBase") == 0)
		{
			const int size = mTlens[strc[0]];
			if (size == 8 || size == 16)
				mPtrLen = size / 2;
		}

		mStructReverse.insert(strc[0], i);
		mTypeLookup.insert(b3HashString(mTypes[strc[0]]), i);
	}

	for (i = 0; i < mStructs.size(); ++i)
	{
		const short *structure = mStructs[i];
		int remaining = mTlens[structure[0]];
		for (int j = 0; j < structure[1]; ++j)
		{
			const short memberType = structure[2 + 2 * j];
			const short memberName = structure[3 + 2 * j];
			const auto &member = m_Names[memberName];
			const int width = member.m_isPointer ? mPtrLen : mTlens[memberType];
			const int count = member.m_dim0 * member.m_dim1;
			if ((member.m_isPointer && mPtrLen != 4 && mPtrLen != 8) ||
				width <= 0 || count > remaining / width)
			{
				mStructs.clear();
				return;
			}
			remaining -= width * count;
		}
	}

	std::vector<int> heights(mStructs.size());
	for (i = 0; i < mStructs.size(); ++i)
	{
		if (embeddedStructHeight(i, 0, heights.data()) < 0)
		{
			mStructs.clear();
			return;
		}
	}
}

int bDNA::embeddedStructHeight(int index, int depth, int *heights)
{
	constexpr int maxDepth = 256;
	if (depth == maxDepth || heights[index] < 0)
		return -1;
	if (heights[index] > 0)
		return heights[index] <= maxDepth - depth ? heights[index] : -1;

	heights[index] = -1;
	int height = 1;
	const short *strc = mStructs[index];
	for (int i = 0; i < strc[1]; ++i)
	{
		const short *member = strc + 2 + 2 * i;
		const int nested = getReverseType(member[0]);
		if (nested == -1 || isPointer(member[1]))
			continue;
		const int childHeight = embeddedStructHeight(nested, depth + 1, heights);
		if (childHeight < 0)
			return -1;
		if (childHeight >= height)
			height = childHeight + 1;
	}
	heights[index] = height;
	return height;
}

// ----------------------------------------------------- //
int bDNA::getArraySize(char *string)
{
	int ret = 1;
	int len = strlen(string);

	char *next = 0;
	for (int i = 0; i < len; i++)
	{
		char c = string[i];

		if (c == '[')
			next = &string[i + 1];
		else if (c == ']')
			if (next)
				ret *= atoi(next);
	}

	//	print (string << ' ' << ret);
	return ret;
}

void bDNA::dumpTypeDefinitions()
{
	int i;

	int numTypes = mTypes.size();

	for (i = 0; i < numTypes; i++)
	{
	}

	for (i = 0; i < (int)mStructs.size(); i++)
	{
		int totalBytes = 0;
		short *oldStruct = mStructs[i];

		int oldLookup = getReverseType(oldStruct[0]);
		if (oldLookup == -1)
		{
			mCMPFlags[i] = FDF_NONE;
			continue;
		}

		short *newStruct = mStructs[oldLookup];
		char *typeName = mTypes[newStruct[0]];
		printf("%3d: %s ", i, typeName);

		//char *name = mNames[oldStruct[1]];
		int len = oldStruct[1];
		printf(" (%d fields) ", len);
		oldStruct += 2;

		printf("{");
		int j;
		for (j = 0; j < len; ++j, oldStruct += 2)
		{
			const char *name = m_Names[oldStruct[1]].m_name;
			printf("%s %s", mTypes[oldStruct[0]], name);
			int elemNumBytes = 0;
			int arrayDimensions = getArraySizeNew(oldStruct[1]);

			if (m_Names[oldStruct[1]].m_isPointer)
			{
				elemNumBytes = VOID_IS_8 ? 8 : 4;
			}
			else
			{
				elemNumBytes = getLength(oldStruct[0]);
			}
			printf(" /* %d bytes */", elemNumBytes * arrayDimensions);

			if (j == len - 1)
			{
				printf(";}");
			}
			else
			{
				printf("; ");
			}
			totalBytes += elemNumBytes * arrayDimensions;
		}
		printf("\ntotalBytes=%d\n\n", totalBytes);
	}

#if 0
	/* dump out display of types and their sizes */
	for (i=0; i<bf->types_count; ++i) {
		/* if (!bf->types[i].is_struct)*/
		{
			printf("%3d: sizeof(%s%s)=%d",
				i,
				bf->types[i].is_struct ? "struct " : "atomic ",
				bf->types[i].name, bf->types[i].size);
			if (bf->types[i].is_struct) {
				int j;
				printf(", %d fields: { ", bf->types[i].fieldtypes_count);
				for (j=0; j<bf->types[i].fieldtypes_count; ++j) {
					printf("%s %s",
						bf->types[bf->types[i].fieldtypes[j]].name,
						bf->names[bf->types[i].fieldnames[j]]);
					if (j == bf->types[i].fieldtypes_count-1) {
						printf(";}");
					} else {
						printf("; ");
					}
				}
			}
			printf("\n\n");

		}
	}
#endif
}

//eof
