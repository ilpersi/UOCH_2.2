/******************************************************************************\
* 
* 
*  Copyright (C) 2004 Daniel 'Necr0Potenc3' Cavalcanti
* 
* 
*  This program is free software; you can redistribute it and/or modify
*  it under the terms of the GNU General Public License as published by
*  the Free Software Foundation; either version 2 of the License, or
*  (at your option) any later version.
* 
*  This program is distributed in the hope that it will be useful,
*  but WITHOUT ANY WARRANTY; without even the implied warranty of
*  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*  GNU General Public License for more details.
* 
* 	Dec 28th, 2004 -- this module contains an assembly of nifty functions ;)
*   Jan 21th, 2005 -- added the functions GetFunctionUnsafe and FindCave
* 
\******************************************************************************/

#include <windows.h>
#include "CrackTools.h"


/* given a position inside a function, track the beginning of the function and the address */
/* slower than GetFunctionRef haha */
int GetFunctionByRef(BYTE *Buf, DWORD BufSize, DWORD PosInFunction)
{
	DWORD i = 0;

	/* go down from where we are in the buffer till the beginning */
	for(i = PosInFunction; i > 0; i--)
	{
		/* search for a CALL <this position> */
		if(GetFunctionRef(Buf, BufSize, i, 1) != -1)
			return i;
	}

	return -1;
}

/*
* compilers leave "filling" bytes between functions sometimes (dont ask me why)
* it's NOP (0x90) for old M$ compilers and BPX/INT3 (0xCC) for newer ones
* (the 7.x clients) and other compilers
* walk back to the first byte that follows NOPCount filling bytes
* It's not very safe (thus the name Unsafe) but it works :)
* this should be used in case GetFunctionByRef fails
*/
int GetFunctionUnsafe(BYTE *Buf, DWORD BufSize, DWORD PosInFunction, DWORD NOPCount)
{
	DWORD i = 0, j = 0;
	BYTE Fill = 0;

	/* go down from where we are in the buffer till the beginning */
	for(i = PosInFunction; i > NOPCount; i--)
	{
		Fill = Buf[i - 1];
		if(Fill != 0x90 && Fill != 0xCC)
			continue;

		/* still inside the filling */
		if(Buf[i] == Fill)
			continue;

		/* check if the bytes before this one are all fill bytes */
		for(j = 1; j <= NOPCount; j++)
		{
			if(Buf[i - j] != Fill)
				break;
		}

		if(j > NOPCount)
			return i;
	}

	return -1;
}

/* finds a cave of CaveSize zeroes in Buf */
int FindCave(BYTE *Buf, DWORD BufSize, DWORD StartAt, DWORD CaveSize)
{
	DWORD i = 0;
	BYTE *Cave = NULL;

	Cave = (BYTE*)malloc(CaveSize);
	memset(Cave, 0, sizeof(Cave));

	for(i = StartAt; i < BufSize - CaveSize; i++)
	{
		if(!memcmp(Buf + i, Cave, CaveSize))
		{
			free(Cave);
			return i;
		}
	}


	return -1;
}


/* tries to find a "CALL func" in buf. returns -1 if not found */
/* VERY slow... reliable though */
int GetFunctionRef(BYTE *Buf, DWORD BufSize, DWORD Function, DWORD Which)
{
	DWORD Count = 0, Call = 0, i = 0;
	char Ref[5] = { 0xe8, 0x00, 0x00, 0x00, 0x00 };

	for(i = 0; i < BufSize - sizeof(Ref); i++)
    {
		/* if this doesn't even look like a call, skip */
		if(Buf[i] != 0xe8)
			continue;

		/* search for CALL (to-from-5) */
        Call = Function - i - 5;
		memcpy(Ref + 1, &Call, sizeof(DWORD));
		if(!memcmp(Buf + i, Ref, 5))
		{
			Count++;
			if(Count >= Which)
				return i;
		}
	}

	return -1;
}

/*
* the section table of the PE in Buf, NULL if Buf is not a PE
* clients up to 7.0.118 have the same file offsets and RVAs, but 7.0.119+ clients
* align their sections to 0x200 in the file and to 0x1000 in memory
*/
static IMAGE_SECTION_HEADER* GetSections(BYTE *Buf, DWORD BufSize, WORD *Count)
{
	IMAGE_DOS_HEADER *idh = (IMAGE_DOS_HEADER *)Buf;
	IMAGE_FILE_HEADER *ifh = NULL;
	DWORD SectionsPos = 0;

	if(BufSize < sizeof(IMAGE_DOS_HEADER) || idh->e_magic != IMAGE_DOS_SIGNATURE)
		return NULL;
	if((DWORD)idh->e_lfanew + 4 + sizeof(IMAGE_FILE_HEADER) > BufSize || *(DWORD*)(Buf + idh->e_lfanew) != IMAGE_NT_SIGNATURE)
		return NULL;

	ifh = (IMAGE_FILE_HEADER *)(Buf + idh->e_lfanew + 4);
	SectionsPos = idh->e_lfanew + 4 + sizeof(IMAGE_FILE_HEADER) + ifh->SizeOfOptionalHeader;
	if(SectionsPos + ifh->NumberOfSections * sizeof(IMAGE_SECTION_HEADER) > BufSize)
		return NULL;

	*Count = ifh->NumberOfSections;
	return (IMAGE_SECTION_HEADER *)(Buf + SectionsPos);
}

/* file offset -> RVA. returns Offset if it's not inside a section (the headers) */
DWORD OffsetToRva(BYTE *Buf, DWORD BufSize, DWORD Offset)
{
	IMAGE_SECTION_HEADER *ish = NULL;
	WORD Count = 0, i = 0;

	ish = GetSections(Buf, BufSize, &Count);
	for(i = 0; ish != NULL && i < Count; i++)
	{
		if(Offset >= ish[i].PointerToRawData && Offset < ish[i].PointerToRawData + ish[i].SizeOfRawData)
			return ish[i].VirtualAddress + (Offset - ish[i].PointerToRawData);
	}

	return Offset;
}

/* RVA -> file offset. returns Rva if it's not inside a section's raw data */
DWORD RvaToOffset(BYTE *Buf, DWORD BufSize, DWORD Rva)
{
	IMAGE_SECTION_HEADER *ish = NULL;
	WORD Count = 0, i = 0;

	ish = GetSections(Buf, BufSize, &Count);
	for(i = 0; ish != NULL && i < Count; i++)
	{
		if(Rva >= ish[i].VirtualAddress && Rva < ish[i].VirtualAddress + ish[i].SizeOfRawData)
			return ish[i].PointerToRawData + (Rva - ish[i].VirtualAddress);
	}

	return Rva;
}

/* searches for the Which-th PUSH <offset of text> */
int GetTextRef(BYTE *Buf, DWORD BufSize, DWORD ImageBase, const char *Text, BOOL Exact, int Which)
{
	return GetTextRefOp(Buf, BufSize, ImageBase, Text, Exact, 0x68, Which);
}

/*
* searches for the Which-th <Opcode> <offset of text>
* the opcode must take a 32 bit immediate, like PUSH (0x68) or MOV ECX (0xB9)
*/
int GetTextRefOp(BYTE *Buf, DWORD BufSize, DWORD ImageBase, const char *Text, BOOL Exact, BYTE Opcode, int Which)
{
	BYTE RefText[5] = { 0x00, 0x00, 0x00, 0x00, 0x00 };
	unsigned int TextPos = 0, TextRef = 0;

	/* find the text's position, if Exact is true, it will include the null char in the search */
	TextPos = FleXSearch((BYTE*)Text, Buf, (DWORD)(strlen(Text) + Exact), BufSize, 0, 0x100, 1);
	if(TextPos == -1)
		return -2;

	/* the text's address in memory */
	TextPos = ImageBase + OffsetToRva(Buf, BufSize, TextPos);

	/* find <Opcode> <offset of text> */
	RefText[0] = Opcode;
	memcpy(RefText + 1, &TextPos, sizeof(TextPos));
	TextRef = FleXSearch(RefText, Buf, sizeof(RefText), BufSize, 0, 0x100, Which);

	/* returns -1 if not found */
	return TextRef;
}

int FleXSearch(BYTE *Src, BYTE *Buf, DWORD SrcSize, DWORD BufSize, DWORD StartAt, int FlexByte, DWORD Which)
{
    DWORD Count = 0, i = 0, j = 0;
	BOOL UseFlex = FlexByte & 100;
	BYTE FByte = FlexByte & 0xff;
    
    for(i = StartAt; i < BufSize - SrcSize; i++)
    {
        /* check if we can read src_size bytes from this location */
        if(IsBadReadPtr((void*)(Buf + 1), SrcSize))
            return 0;
            
		/* compare src_size from src against src_size bytes from buf */
		for(j = 0; j < SrcSize; j++)
		{
			/* if there's a difference and this isn't the flex_byte, move on */
			if((UseFlex && Src[j] != FByte) && Src[j] != Buf[i + j])
				break;
			else if(!UseFlex && Src[j] != Buf[i + j])
				break;

			/* if its the last byte for comparison, everything matched */
			if(j == (SrcSize - 1))
			{
				Count++;
				if(Count >= Which)
					return i;
			}
		}
  }

	/* if it got this far, then couldnt find it */
	return -1;
}

/* like FleXSearch, but only checks if Src is at Buf + Pos */
BOOL FleXMatch(BYTE *Src, BYTE *Buf, DWORD SrcSize, DWORD BufSize, DWORD Pos, int FlexByte)
{
	DWORD j = 0;
	BOOL UseFlex = FlexByte & 100;
	BYTE FByte = FlexByte & 0xff;

	if(Pos >= BufSize || SrcSize > BufSize - Pos)
		return FALSE;

	for(j = 0; j < SrcSize; j++)
	{
		if(UseFlex && Src[j] == FByte)
			continue;
		if(Src[j] != Buf[Pos + j])
			return FALSE;
	}

	return TRUE;
}

BYTE ByteNotInBuf(BYTE *Buf, DWORD BufSize)
{
	BYTE i = 0;
	DWORD j = 0;

	for(i = 0; i < 0xFF; i++)
	{
        for(j = 0; j < BufSize; j++)
		{
			if(Buf[j] == i)
				break;

			if(j == (BufSize - 1))
				return i;
		}
	}

	return 0xFF;
}
