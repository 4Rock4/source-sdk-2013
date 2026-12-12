#pragma once

#include "winlite.h"
#include "tier0/icommandline.h"
#include <intrin.h>

// Keep build-specific addresses separate from the save/restore adapters below.
// Each entry was checked against the matching DLL's native field descriptors.
struct EpisodicLegacyVPhysicsBuild_t
{
	DWORD nTimestamp;
	DWORD nImageSize;
	DWORD nReadId[2];
	DWORD nPointerOps;
	DWORD nObjectListOps;
	DWORD nSaveListStride;
	DWORD nRestoreListStride;
};

// This reader uses the legacy 32-bit IDs already present in these saves.
static const byte *EpisodicLegacyVPhysicsModule( const EpisodicLegacyVPhysicsBuild_t **ppBuild = NULL )
{
	if ( ppBuild )
		*ppBuild = NULL;

	if ( !CommandLine()->FindParm( "-episodic_fix_physrestore" ) )
		return NULL;

	const byte *pModule = reinterpret_cast<const byte *>( GetModuleHandleW( L"vphysics.dll" ) );
	if ( !pModule )
		return NULL;

	const IMAGE_DOS_HEADER *pDos = reinterpret_cast<const IMAGE_DOS_HEADER *>( pModule );
	const IMAGE_NT_HEADERS64 *pPE = reinterpret_cast<const IMAGE_NT_HEADERS64 *>( pModule + pDos->e_lfanew );
	if ( pPE->Signature != IMAGE_NT_SIGNATURE || pPE->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 )
		return NULL;

	static const EpisodicLegacyVPhysicsBuild_t s_Builds[] =
	{
		// SDK Base 2013 Multiplayer public, build 17413218.
		{ 0x67B40EF3, 0x15D000, { 0x303C0, 0x3055C }, 0x11CE10, 0x11CE18, 0x2F8FF, 0x2FA59 },
		// TF2 public, build 26937511.
		{ 0x6B01F351, 0x166000, { 0x310D0, 0x3126C }, 0x124E10, 0x124E18, 0x3060F, 0x30769 },
		// TF2 public, build 27300961.
		{ 0x6B16275E, 0x145000, { 0x31D80, 0x31F1C }, 0x122E10, 0x122E18, 0x312BF, 0x31419 },
		// TF2 public, build 27330496.
		{ 0x6B1C58E5, 0x145000, { 0x31D20, 0x31EBC }, 0x122E10, 0x122E18, 0x3125F, 0x313B9 },
	};

	// Both native call sites read one int into storage for a 64-bit object ID.
	static const byte s_ReadId[] = { 0x45, 0x8D, 0x41, 0x01, 0xFF, 0x50, 0x78 };
	for ( int i = 0; i < ARRAYSIZE( s_Builds ); ++i )
	{
		const EpisodicLegacyVPhysicsBuild_t &build = s_Builds[i];
		if ( pPE->FileHeader.TimeDateStamp != build.nTimestamp ||
			pPE->OptionalHeader.SizeOfImage != build.nImageSize )
			continue;

		if ( memcmp( pModule + build.nReadId[0], s_ReadId, sizeof( s_ReadId ) ) != 0 ||
			memcmp( pModule + build.nReadId[1], s_ReadId, sizeof( s_ReadId ) ) != 0 )
			return NULL;

		if ( ppBuild )
			*ppBuild = &build;
		return pModule;
	}

	return NULL;
}

static bool EpisodicIsNativeVPhysicsIdRead( const void *pReturnAddress )
{
	const EpisodicLegacyVPhysicsBuild_t *pBuild = NULL;
	const byte *pModule = EpisodicLegacyVPhysicsModule( &pBuild );
	return pModule && ( pReturnAddress == pModule + pBuild->nReadId[0] + 7 ||
						pReturnAddress == pModule + pBuild->nReadId[1] + 7 );
}

#ifndef CLIENT_DLL
static bool EpisodicIsLegacyVehicleWheelField( const typedescription_t *pField, int nBytes )
{
	const EpisodicLegacyVPhysicsBuild_t *pBuild = NULL;
	const byte *pModule = EpisodicLegacyVPhysicsModule( &pBuild );
	return pModule && pField->pSaveRestoreOps == reinterpret_cast<const ISaveRestoreOps *>( pModule + pBuild->nPointerOps ) &&
		   pField->fieldSize == 8 && nBytes == 4 * sizeof( uint64 ) &&
		   !Q_strcmp( pField->fieldName, "m_pWheels" );
}

class CEpisodicLegacyWheelRestore : public CRestore
{
public:
	CEpisodicLegacyWheelRestore( CSaveRestoreData *pData, const uint64 *pPackedWheels )
		: CRestore( pData ), m_pPackedWheels( pPackedWheels ), m_iWheel( 0 )
	{
	}

	int ReadInt( int *pValue, int count, int nBytesAvailable ) override
	{
		Assert( count == 1 && nBytesAvailable == 0 );

		// The old writer stepped by 4 bytes through an array of 8-byte pointers.
		// Its eight words contain the low/high halves of the first four wheels.
		const uint64 nId = m_iWheel < 4 ? static_cast<uint32>( m_pPackedWheels[m_iWheel] ) : 0;
		++m_iWheel;
		memcpy( pValue, &nId, sizeof( nId ) );
		return 1;
	}

private:
	const uint64 *m_pPackedWheels;
	int m_iWheel;
};


// This native custom field uses a 4-byte vector stride for 8-byte pointers.
static bool EpisodicIsLegacyPhysicsObjectListField( const typedescription_t *pField )
{
	const EpisodicLegacyVPhysicsBuild_t *pBuild = NULL;
	const byte *pModule = EpisodicLegacyVPhysicsModule( &pBuild );
	if ( !pModule || pField->fieldSize != 1 || Q_strcmp( pField->fieldName, "m_objectList" ) ||
		 pField->pSaveRestoreOps != reinterpret_cast<const ISaveRestoreOps *>( pModule + pBuild->nObjectListOps ) )
		return false;

	static const byte s_SaveStride[] = { 0x48, 0x8D, 0x14, 0x98 };
	static const byte s_RestoreStride[] = { 0x4C, 0x8D, 0x34, 0xB0 };
	return memcmp( pModule + pBuild->nSaveListStride, s_SaveStride, sizeof( s_SaveStride ) ) == 0 &&
		   memcmp( pModule + pBuild->nRestoreListStride, s_RestoreStride, sizeof( s_RestoreStride ) ) == 0;
}

// A negative marker distinguishes complete ID lists from the old packed words.
static const int EPISODIC_PHYSICS_OBJECT_LIST_VERSION = -1;

static void EpisodicSavePhysicsObjectList( const SaveRestoreFieldInfo_t &fieldInfo, ISave *pSave )
{
	const CUtlVector<void *> *pObjects = static_cast<const CUtlVector<void *> *>( fieldInfo.pField );
	const int nCount = pObjects->Count();
	pSave->WriteInt( &EPISODIC_PHYSICS_OBJECT_LIST_VERSION );
	pSave->WriteInt( &nCount );
	for ( int i = 0; i < nCount; ++i )
	{
		// Match the 32-bit IDs used by this vphysics build's remapping table.
		const uint32 nId = static_cast<uint32>( reinterpret_cast<uintp>( ( *pObjects )[i] ) );
		pSave->WriteInt( reinterpret_cast<const int *>( &nId ) );
	}
}

class CEpisodicPhysicsObjectIdRestore : public CRestore
{
public:
	CEpisodicPhysicsObjectIdRestore( CSaveRestoreData *pData, uint32 nId )
		: CRestore( pData ), m_nId( nId )
	{
	}

	int ReadInt( int *pValue, int count, int nBytesAvailable ) override
	{
		Assert( count == 1 && nBytesAvailable == 0 );
		const uint64 nId = m_nId;
		memcpy( pValue, &nId, sizeof( nId ) );
		return 1;
	}

private:
	uint32 m_nId;
};

static void EpisodicRestorePhysicsObjectList( const SaveRestoreFieldInfo_t &fieldInfo,
	CRestore *pRestore, CSaveRestoreData *pData, int nBytes )
{
	CUtlVector<void *> *pObjects = static_cast<CUtlVector<void *> *>( fieldInfo.pField );
	pObjects->RemoveAll();
	if ( nBytes < sizeof( int ) )
	{
		Warning( "Invalid physics object list header\n" );
		return;
	}

	int nCount = pRestore->ReadInt();
	nBytes -= sizeof( int );
	const bool bFixedFormat = nCount == EPISODIC_PHYSICS_OBJECT_LIST_VERSION;
	if ( bFixedFormat )
	{
		if ( nBytes < sizeof( int ) )
		{
			Warning( "Invalid physics object list count\n" );
			return;
		}
		nCount = pRestore->ReadInt();
		nBytes -= sizeof( int );
	}
	if ( nCount < 0 || nCount > nBytes / static_cast<int>( sizeof( int ) ) )
	{
		Warning( "Invalid physics object list size\n" );
		return;
	}

	const EpisodicLegacyVPhysicsBuild_t *pBuild = NULL;
	const byte *pModule = EpisodicLegacyVPhysicsModule( &pBuild );
	if ( !pModule )
		return;
	ISaveRestoreOps *pPointerOps = reinterpret_cast<ISaveRestoreOps *>( const_cast<byte *>( pModule ) + pBuild->nPointerOps );
	typedescription_t pointerField = *fieldInfo.pTypeDesc;
	pointerField.fieldSize = 1;
	pointerField.fieldSizeInBytes = sizeof( void * );
	SaveRestoreFieldInfo_t pointerInfo = { NULL, fieldInfo.pOwner, &pointerField };

	// Old saves contain low/high words of only the first ceil(count / 2) pointers.
	const int nRecoverable = bFixedFormat ? nCount : nCount / 2 + nCount % 2;
	pObjects->SetCount( nRecoverable );
	for ( int i = 0; i < nCount; ++i )
	{
		const uint32 nId = static_cast<uint32>( pRestore->ReadInt() );
		if ( bFixedFormat || i % 2 == 0 )
		{
			const int nObject = bFixedFormat ? i : i / 2;
			pointerInfo.pField = &( *pObjects )[nObject];
			CEpisodicPhysicsObjectIdRestore idRestore( pData, nId );
			pPointerOps->Restore( pointerInfo, &idRestore );
		}
	}
	if ( nRecoverable < nCount )
	{
		Warning( "Legacy physics object list: restored %d of %d saved references; "
			"the remaining IDs were not written. Make a fresh save with the fix.\n",
			nRecoverable, nCount );
	}
}
#endif // !CLIENT_DLL
