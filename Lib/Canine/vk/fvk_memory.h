//////////////////////////////////////////////////////////////////////////////////////
// fvk_memory.h - Buffers and images on the graphics card, and data that lasts for one frame.
//////////////////////////////////////////////////////////////////////////////////////

#ifndef _FVK_MEMORY_H_
#define _FVK_MEMORY_H_ 1

#include <vector>

#include "fvk_device.h"


struct FVkBuffer_t {
	VkBuffer hBuffer;
	VmaAllocation hMemory;
};

struct FVkImageDesc_t {
	VkFormat nFormat;
	VkExtent2D Size;
	u32 nLevels;
	VkImageUsageFlags nUsage;
	VkComponentMapping Swizzle;		// Which channel a shader gets for which. Empty: as they are
};

struct FVkImage_t {
	VkImage hImage;
	VkImageView hView;			// Of all levels
	VmaAllocation hMemory;
	FVkImageDesc_t Desc;
};

// Memory that the processor writes and the card reads
struct FVkFrameData_t {
	void *pData;				// Only for writing. Reading from it is very slow
	VkBuffer hBuffer;
	VkDeviceSize nOffset;		// Where pData is in hBuffer
};


extern void fvk_memory_Destroy( void );

// The card is done with the last frame that had this number.
extern void fvk_memory_BeginFrame( u32 nFrame );


// For things that stay. fvk_upload.h fills them. Destroying one is allowed at any time: it goes when the
// card has finished the frames that may use it. The struct is cleared, and an empty one is fine too.
extern bool fvk_memory_CreateBuffer( u32 nBytes, VkBufferUsageFlags nUsage, FVkBuffer_t *pBuffer );
extern void fvk_memory_DestroyBuffer( FVkBuffer_t *pBuffer );
extern bool fvk_memory_CreateImage( const FVkImageDesc_t &Desc, FVkImage_t *pImage );
extern void fvk_memory_DestroyImage( FVkImage_t *pImage );


// For vertices, indices and constants that are made anew for each frame. The memory is for this frame
// alone, and nobody has to free it. nOffset is a multiple of nAlign, which can be any number, such as the
// size of a vertex.
extern bool fvk_memory_AllocFrameData( u32 nBytes, u32 nAlign, FVkFrameData_t *pData );


// Hands out memory from one end to the other, and gets all of it back at once. It grows when needed.
class CFVkStack {
public:
	CFVkStack( u32 nBlockBytes, VkBufferUsageFlags nUsage ) : m_nBlockBytes( nBlockBytes ), m_nUsage( nUsage ) {}

	bool Alloc( u32 nBytes, u32 nAlign, FVkFrameData_t *pData );
	u32 GetUsedBytes( void ) const { return m_nUsedBytes; }

	// The card must be done with it. Keeps nKeepBlocks of the blocks for the next time.
	void Reset( u32 nKeepBlocks );

private:
	struct Block_t {
		FVkBuffer_t Buffer;
		u8 *pData;
		u32 nBytes;
	};

	bool _AddBlock( u32 nBytes );

	u32 m_nBlockBytes;
	VkBufferUsageFlags m_nUsage;
	std::vector<Block_t> m_Blocks;
	size_t m_nBlock = 0;		// The one that is being filled
	u32 m_nAt = 0;				// How far
	u32 m_nUsedBytes = 0;		// In all blocks
};

#endif
