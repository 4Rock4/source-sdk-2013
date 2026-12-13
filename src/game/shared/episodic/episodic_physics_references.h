#pragma once

#include <limits.h>
#include <string.h>

#include "tier0/icommandline.h"
#include "utlmap.h"
#include "utlvector.h"
#include "isaverestore.h"
#include "vphysics_interface.h"

// Game-owned reference remapping. No module addresses or native pointer ops.
// Native serialization is retained for the non-reference parts of templates.
static const short EPISODIC_PHYSICS_REFERENCE_VERSION = 6;
static const int EPISODIC_PHYSICS_OBJECT_LIST_VERSION = -1;

inline bool EpisodicPhysicsFixEnabled()
{
	return CommandLine()->FindParm( "-episodic_fix_physrestore" ) != 0;
}

class CEpisodicPhysicsReferences
{
public:
	CEpisodicPhysicsReferences()
	{
		SetDefLessFunc( m_SaveIds );
		SetDefLessFunc( m_Restored );
	}

	void Clear()
	{
		m_SaveIds.RemoveAll();
		m_Restored.RemoveAll();
	}

	uint32 SaveId( void *pObject )
	{
		if ( !pObject )
			return 0;

		int index = m_SaveIds.Find( pObject );

		if ( index != m_SaveIds.InvalidIndex() )
			return m_SaveIds[index];

		if ( m_SaveIds.Count() == INT_MAX )
			Error( "Episodic physics: too many saved references\n" );

		uint32 id = static_cast<uint32>( m_SaveIds.Count() ) + 1;
		m_SaveIds.Insert( pObject, id );

		return id;
	}
	void Register( uint32 id, void *pObject )
	{
		if ( !id || !pObject )
			Error( "Episodic physics: invalid restored object ID\n" );

		int index = m_Restored.Find( id );

		if ( index != m_Restored.InvalidIndex() )
		{
			if ( m_Restored[index] != pObject )
				Error( "Episodic physics: duplicate restored ID %u (legacy ID collision?)\n", id );

			return;
		}

		m_Restored.Insert( id, pObject );
	}

	void *Resolve( uint32 id ) const
	{
		if ( !id )
			return NULL;

		int index = m_Restored.Find( id );

		if ( index == m_Restored.InvalidIndex() )
			Error( "Episodic physics: unresolved ID %u; required object was not restored first\n", id );

		return m_Restored[index];
	}

private:
	CUtlMap<void *, uint32, int> m_SaveIds;
	CUtlMap<uint32, void *, int> m_Restored;
};

class CEpisodicPhysicsTransfer;
// The external inline function shares one local static across translation units
// in a game DLL. Native SaveRestore is synchronous and single-threaded.
inline CEpisodicPhysicsTransfer *&EpisodicPhysicsTransfer()
{
	static CEpisodicPhysicsTransfer *pCurrent = NULL;
	return pCurrent;
}

class CEpisodicPhysicsTransfer
{
public:
	CEpisodicPhysicsTransfer( CEpisodicPhysicsReferences &refs, ISave *pSave,
		void *pObject, PhysInterfaceId_t type ) : m_Refs( refs ), m_pSave( pSave ),
			m_pRestore( NULL ), m_pObject( pObject ),
			m_Type( type ), m_bLegacy( false ), m_bRootSeen( false ), m_RootId( 0 ),
			m_pPrevious( EpisodicPhysicsTransfer() )
	{
		EpisodicPhysicsTransfer() = this;
	}

	CEpisodicPhysicsTransfer( CEpisodicPhysicsReferences &refs, IRestore *pRestore,
		PhysInterfaceId_t type, bool legacy ) : m_Refs( refs ), m_pSave( NULL ),
			m_pRestore( pRestore ), m_pObject( NULL ),
			m_Type( type ), m_bLegacy( legacy ), m_bRootSeen( false ), m_RootId( 0 ),
			m_pPrevious( EpisodicPhysicsTransfer() )
	{
		EpisodicPhysicsTransfer() = this;
	}

	~CEpisodicPhysicsTransfer() { EpisodicPhysicsTransfer() = m_pPrevious; }

	bool Matches( const ISave *pSave ) const { return pSave == m_pSave; }
	bool Matches( const IRestore *pRestore ) const { return pRestore == m_pRestore; }

	PhysInterfaceId_t Type() const { return m_Type; }

	bool Legacy() const { return m_bLegacy; }

	CEpisodicPhysicsReferences &References() { return m_Refs; }

	bool WriteRoot( int count, int &value )
	{
		if ( m_bRootSeen )
			return false;

		if ( count != 1 )
			Error( "Episodic physics: unsupported native root ID writer\n" );

		m_RootId = m_Refs.SaveId( m_pObject );

		memcpy( &value, &m_RootId, sizeof( value ) );

		m_bRootSeen = true;
		return true;
	}

	void CheckRootRead( int count, int bytesAvailable ) const
	{
		if ( !m_bRootSeen && ( count != 1 || bytesAvailable != 0 ) )
			Error( "Episodic physics: unsupported native root ID reader\n" );
	}

	void ReadRoot( const int *pValue, int count, int bytesAvailable, int nRead )
	{
		if ( m_bRootSeen )
			return;

		if ( count != 1 || bytesAvailable != 0 || nRead != 1 )
			Error( "Episodic physics: unsupported native root ID reader\n" );

		memcpy( &m_RootId, pValue, sizeof( m_RootId ) );
		m_bRootSeen = true;
	}

	void CheckRoot() const
	{
		if ( !m_bRootSeen || !m_RootId )
			Error( "Episodic physics: native stream has no valid root ID\n" );
	}

	void FinishRestore( bool succeeded, void *pObject )
	{
		CheckRoot();

		if ( !succeeded || !pObject )
			Error( "Episodic physics: native object restore failed (ID %u)\n", m_RootId );
		
		m_Refs.Register( m_RootId, pObject );
	}

private:
	CEpisodicPhysicsTransfer( const CEpisodicPhysicsTransfer & );
	CEpisodicPhysicsTransfer &operator=( const CEpisodicPhysicsTransfer & );
	CEpisodicPhysicsReferences &m_Refs;
	ISave *m_pSave;
	IRestore *m_pRestore;
	void *m_pObject;
	PhysInterfaceId_t m_Type;
	bool m_bLegacy;
	bool m_bRootSeen;
	uint32 m_RootId;
	CEpisodicPhysicsTransfer *m_pPrevious;
};

enum EpisodicPhysicsField_t 
{ 
	EPHYS_NATIVE_VALUE,
	EPHYS_REFERENCE,
	EPHYS_REFERENCE_LIST
};

struct EpisodicPhysicsFieldSchema_t
{
	PhysInterfaceId_t type;
	const char *pClass;
	const char *pField;
	int count;
	EpisodicPhysicsField_t kind;
};

// Match the serialization schema supplied by VPhysics, never a build number,
// module address, callback address, or hard-coded member offset.
inline EpisodicPhysicsField_t EpisodicPhysicsField( const datamap_t *pMap,
	const typedescription_t *pField, PhysInterfaceId_t type )
{
	if ( !pMap || !pMap->dataClassName || !pField || !pField->fieldName )
		Error( "Episodic physics: missing field schema\n" );

	const char *pClass = pMap->dataClassName;
	const char *pName = pField->fieldName;

	static const EpisodicPhysicsFieldSchema_t schema[] =
	{
		{ PIID_IPHYSICSCONSTRAINT, "vphysics_save_cphysicsconstraint_t", "pGroup", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSCONSTRAINT, "vphysics_save_cphysicsconstraint_t", "pObjReference", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSCONSTRAINT, "vphysics_save_cphysicsconstraint_t", "pObjAttached", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSSPRING, "vphysics_save_cphysicsspring_t", "pObjStart", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSSPRING, "vphysics_save_cphysicsspring_t", "pObjEnd", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vphysics_save_cvehiclecontroller_t", "m_pCarBody", 1, EPHYS_REFERENCE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vphysics_save_cvehiclecontroller_t", "m_pWheels", 8, EPHYS_REFERENCE },
		{ PIID_IPHYSICSMOTIONCONTROLLER, "vphysics_save_motioncontroller_t", "m_objectList", 1, EPHYS_REFERENCE_LIST },
		// Material indices have their own native value serializer, not ID remapping.
		// Embedded templates have their own datamap class, while retaining the
		// enclosing physics operation's interface type.
		{ PIID_IPHYSICSOBJECT, "vphysics_save_cphysicsobject_t", "materialIndex", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSOBJECT, "vphysics_save_cshadowcontroller_t", "savedMaterial", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSSHADOWCONTROLLER, "vphysics_save_cshadowcontroller_t", "savedMaterial", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vehicle_operatingparams_t", "skidMaterial", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vehicle_wheelparams_t", "materialIndex", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vehicle_wheelparams_t", "brakeMaterialIndex", 1, EPHYS_NATIVE_VALUE },
		{ PIID_IPHYSICSVEHICLECONTROLLER, "vehicle_wheelparams_t", "skidMaterialIndex", 1, EPHYS_NATIVE_VALUE },
	};

	for ( int i = 0; i < ARRAYSIZE( schema ); ++i )
	{
		const EpisodicPhysicsFieldSchema_t &entry = schema[i];
		if ( type != entry.type || Q_strcmp( pClass, entry.pClass ) || Q_strcmp( pName, entry.pField ) )
			continue;

		if ( pField->fieldType != FIELD_CUSTOM || pField->fieldSize != entry.count || !pField->pSaveRestoreOps )
			Error( "Episodic physics: incompatible schema %s::%s (type %d, count %d)\n",
				pClass, pName, pField->fieldType, pField->fieldSize );

		return entry.kind;
	}

	// Ordinary fields continue through the native template serializer. Unknown
	// custom fields cannot safely fall back to its unused reference-ID map.
	if ( pField->fieldType == FIELD_CUSTOM )
		Error( "Episodic physics: unsupported custom schema %s::%s (%d elements)\n",
			pClass, pName, pField->fieldSize );

	return EPHYS_NATIVE_VALUE;
}

inline void EpisodicValidatePhysicsSchema( const datamap_t *pMap,
	const typedescription_t *pFields, int fieldCount, PhysInterfaceId_t type )
{
	if ( fieldCount < 0 || ( fieldCount && !pFields ) )
		Error( "Episodic physics: invalid native field table\n" );

	for ( int i = 0; i < fieldCount; ++i )
	{
		if ( pFields[i].flags & FTYPEDESC_SAVE )
			EpisodicPhysicsField( pMap, &pFields[i], type );
	}
}

// Check real stream and enclosing-block bounds before a scoped physics read.
// ReadSimple's return value alone does not report BufferReadBytes failures.
inline void EpisodicValidatePhysicsRead( const IRestore *pRestore, int bytes,
	int position, int available, int blockEnd )
{
	CEpisodicPhysicsTransfer *pTransfer = EpisodicPhysicsTransfer();
	if ( !pTransfer || !pTransfer->Matches( pRestore ) )
		return;

	if ( bytes < 0 || position < 0 || available < 0 || bytes > available ||
		( blockEnd != -1 && ( blockEnd < position || bytes > blockEnd - position ) ) )
			Error( "Episodic physics: read exceeds save buffer or block (position %d, bytes %d)\n", position, bytes );
}

inline void EpisodicWritePhysicsId( ISave *pSave, uint32 id )
{
	int word;
	memcpy( &word, &id, sizeof( word ) );
	pSave->WriteInt( &word );
}

inline uint32 EpisodicReadPhysicsId( IRestore *pRestore )
{
	uint32 id;
	int word = pRestore->ReadInt();
	memcpy( &id, &word, sizeof( id ) );
	return id;
}

inline bool EpisodicSavePhysicsField( ISave *pSave, const datamap_t *pMap,
	const SaveRestoreFieldInfo_t &info )
{
	CEpisodicPhysicsTransfer *pTransfer = EpisodicPhysicsTransfer();
	if ( !pTransfer || !pTransfer->Matches( pSave ) )
		return false;

	pTransfer->CheckRoot();
	EpisodicPhysicsField_t kind = EpisodicPhysicsField( pMap, info.pTypeDesc, pTransfer->Type() );

	if ( kind == EPHYS_NATIVE_VALUE )
		return false;

	if ( kind == EPHYS_REFERENCE_LIST )
	{
		const CUtlVector<void *> *pObjects = static_cast<const CUtlVector<void *> *>( info.pField );
		int count = pObjects->Count();

		// Custom field lengths are unsigned shorts in the Source save format.
		if ( count < 0 || count > USHRT_MAX / static_cast<int>( sizeof( int ) ) - 2 )
			Error( "Episodic physics: object list exceeds save field limit\n" );

		pSave->WriteInt( &EPISODIC_PHYSICS_OBJECT_LIST_VERSION );
		pSave->WriteInt( &count );

		for ( int i = 0; i < count; ++i )
			EpisodicWritePhysicsId( pSave, pTransfer->References().SaveId( ( *pObjects )[i] ) );
	}
	else
	{
		void *const *pObjects = static_cast<void *const *>( info.pField );

		for ( int i = 0; i < info.pTypeDesc->fieldSize; ++i )
			EpisodicWritePhysicsId( pSave, pTransfer->References().SaveId( pObjects[i] ) );
	}

	return true;
}

inline bool EpisodicRestorePhysicsField( IRestore *pRestore, const datamap_t *pMap, const SaveRestoreFieldInfo_t &info, int bytes )
{
	CEpisodicPhysicsTransfer *pTransfer = EpisodicPhysicsTransfer();
	if ( !pTransfer || !pTransfer->Matches( pRestore ) )
		return false;

	pTransfer->CheckRoot();

	EpisodicPhysicsField_t kind = EpisodicPhysicsField( pMap, info.pTypeDesc, pTransfer->Type() );

	if ( kind == EPHYS_NATIVE_VALUE )
		return false;

	if ( kind == EPHYS_REFERENCE_LIST )
	{
		if ( bytes < static_cast<int>( sizeof( int ) ) )
			Error( "Episodic physics: incomplete object list header\n" );

		int count = pRestore->ReadInt();

		bytes -= sizeof( int );

		bool complete = count == EPISODIC_PHYSICS_OBJECT_LIST_VERSION;

		if ( complete )
		{
			if ( bytes < static_cast<int>( sizeof( int ) ) )
				Error( "Episodic physics: incomplete object list count\n" );

			count = pRestore->ReadInt();
			bytes -= sizeof( int );
		}

		if ( ( !pTransfer->Legacy() && !complete ) || count < 0 ||
			bytes % sizeof( int ) || count != bytes / static_cast<int>( sizeof( int ) ) )
				Error( "Episodic physics: invalid object list size or format\n" );

		CUtlVector<void *> *pObjects = static_cast<CUtlVector<void *> *>( info.pField );

		pObjects->RemoveAll();

		int recovered = complete ? count : count / 2 + count % 2;

		pObjects->SetCount( recovered );

		for ( int i = 0; i < count; ++i )
		{
			uint32 id = EpisodicReadPhysicsId( pRestore );
			if ( complete || i % 2 == 0 )
			{
				if ( !id )
					Error( "Episodic physics: null object in motion controller\n" );
					( *pObjects )[complete ? i : i / 2] = pTransfer->References().Resolve( id );
			}
		}

		if ( !complete && recovered < count )
			Warning( "Legacy physics object list: recovered %d of %d references; missing IDs were not saved\n", recovered, count );
	}
	else
	{
		int count = info.pTypeDesc->fieldSize;

		if ( bytes != count * static_cast<int>( sizeof( int ) ) )
			Error( "Episodic physics: invalid reference array size\n" );

		void **pObjects = static_cast<void **>( info.pField );

		if ( pTransfer->Legacy() && count > 1 )
		{
			// Version 5 wrote consecutive words from 64-bit pointers.
			for ( int i = 0; i < count; ++i )
				pObjects[i] = NULL;

			for ( int i = 0; i < count; ++i )
			{
				uint32 id = EpisodicReadPhysicsId( pRestore );
				if ( i % 2 == 0 )
					pObjects[i / 2] = pTransfer->References().Resolve( id );
			}
		}
		else
		{
			for ( int i = 0; i < count; ++i )
				pObjects[i] = pTransfer->References().Resolve( EpisodicReadPhysicsId( pRestore ) );
		}
	}

	return true;
}
