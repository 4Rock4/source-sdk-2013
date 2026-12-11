#pragma once

#include "winlite.h"
// Keep the Win32 alias away from IGameEventManager2::CreateEvent.
#undef CreateEvent

static void EpisodicFixLocalTransfer()
{
	// These RVAs belong to the Windows x64 engine build dated 2025-02-18.
	static const DWORD s_nEngineTimestamp = 0x67B40FC5;
	static const DWORD s_nEngineImageSize = 0x81F000;
	static const DWORD s_nSites[] = { 0x187EF0, 0x187FD8, 0x18800A, 0x188111, 0x18816E };
	static const byte s_OldCode[] = { 0x41, 0xBA, 0xFF, 0xFF, 0xFF, 0xFF };
	// Set the entire 64-bit register to -1. See ValveSoftware/source-sdk-2013 #610.
	static const byte s_NewCode[] = { 0x4D, 0x31, 0xD2, 0x49, 0xF7, 0xD2 };

	byte *pEngine = reinterpret_cast<byte *>( GetModuleHandleW( L"engine.dll" ) );
	if ( !pEngine )
	{
		Warning( "HL2 Episodic LocalTransfer: engine.dll is not loaded.\n" );
		return;
	}

	const IMAGE_DOS_HEADER *pDos = reinterpret_cast<const IMAGE_DOS_HEADER *>( pEngine );
	const IMAGE_NT_HEADERS64 *pPE = reinterpret_cast<const IMAGE_NT_HEADERS64 *>( pEngine + pDos->e_lfanew );
	if ( pPE->Signature != IMAGE_NT_SIGNATURE || pPE->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
		pPE->FileHeader.TimeDateStamp != s_nEngineTimestamp || pPE->OptionalHeader.SizeOfImage != s_nEngineImageSize )
	{
		Warning( "HL2 Episodic LocalTransfer: unsupported engine.dll build.\n" );
		return;
	}

	int nOriginalSites = 0;
	for ( int i = 0; i < ARRAYSIZE( s_nSites ); ++i )
	{
		const byte *pSite = pEngine + s_nSites[i];
		if ( memcmp( pSite, s_OldCode, sizeof( s_OldCode ) ) == 0 )
			++nOriginalSites;
		else if ( memcmp( pSite, s_NewCode, sizeof( s_NewCode ) ) != 0 )
		{
			Warning( "HL2 Episodic LocalTransfer: unexpected engine instruction bytes.\n" );
			return;
		}
	}

	if ( nOriginalSites == 0 )
	{
		Msg( "HL2 Episodic LocalTransfer: already patched.\n" );
		return;
	}
	if ( nOriginalSites != ARRAYSIZE( s_nSites ) )
	{
		Warning( "HL2 Episodic LocalTransfer: found a partial patch.\n" );
		return;
	}

	byte *pFirst = pEngine + s_nSites[0];
	const SIZE_T nBytes = s_nSites[ARRAYSIZE( s_nSites ) - 1] - s_nSites[0] + sizeof( s_NewCode );
	MEMORY_BASIC_INFORMATION memory;
	if ( !VirtualQuery( pFirst, &memory, sizeof( memory ) ) || memory.AllocationBase != pEngine ||
		memory.Protect != PAGE_EXECUTE_READ || pFirst + nBytes > static_cast<byte *>( memory.BaseAddress ) + memory.RegionSize )
	{
		Warning( "HL2 Episodic LocalTransfer: unexpected engine memory protection.\n" );
		return;
	}

	// Client init runs before the first map and the local entity transfer loop.
	DWORD nOldProtection;
	if ( !VirtualProtect( pFirst, nBytes, PAGE_EXECUTE_READWRITE, &nOldProtection ) )
	{
		Warning( "HL2 Episodic LocalTransfer: could not make engine code writable.\n" );
		return;
	}

	for ( int i = 0; i < ARRAYSIZE( s_nSites ); ++i )
		memcpy( pEngine + s_nSites[i], s_NewCode, sizeof( s_NewCode ) );

	const BOOL bFlushed = FlushInstructionCache( GetCurrentProcess(), pFirst, nBytes );
	if ( !bFlushed )
	{
		for ( int i = 0; i < ARRAYSIZE( s_nSites ); ++i )
			memcpy( pEngine + s_nSites[i], s_OldCode, sizeof( s_OldCode ) );
		FlushInstructionCache( GetCurrentProcess(), pFirst, nBytes );
	}

	DWORD nTemporaryProtection;
	if ( !VirtualProtect( pFirst, nBytes, nOldProtection, &nTemporaryProtection ) )
		Warning( "HL2 Episodic LocalTransfer: could not restore engine page protection.\n" );

	if ( bFlushed )
		Msg( "HL2 Episodic LocalTransfer: patched 5 instructions.\n" );
	else
		Warning( "HL2 Episodic LocalTransfer: instruction cache flush failed. Patch reverted.\n" );
}
