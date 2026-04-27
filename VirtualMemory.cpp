#include "MemoryConstants.h"
#include "VirtualMemory.h"
#include "PhysicalMemory.h"

/**
 * Initializes a frame by setting all entries to zero.
 *
 * @param frame The frame to be initialized.
 */
void clearAndInitializeTable(int frame) {
    for (int i = 0; i < PAGE_SIZE; ++i) {
        PMwrite(frame * PAGE_SIZE + i, 0);
    }
}

void VMinitialize() {
    clearAndInitializeTable(0); // Initialize frame 0
}


/**
 * Extracts the offset and logical address from a virtual address.
 *
 * @param virtualAddress The virtual address to be split.
 * @param offset Reference to the variable where the offset will be stored.
 * @param logicAddress Reference to the variable where the logical address will be stored.
 */
void extract_address_parts(uint64_t virtualAddress, uint64_t& offset, uint64_t& logicAddress) {
    uint64_t mask = (1ULL << OFFSET_WIDTH) - 1;
    offset = virtualAddress & mask;
    logicAddress = virtualAddress >> OFFSET_WIDTH;
}


/**
 * Locates a frame in the memory hierarchy.
 *
 * @param currentFrame The current frame being examined.
 * @param pageIndex The index of the page within the frame.
 * @param depth The current depth in the page table hierarchy.
 * @param parentFrame Reference to the parent frame if a free frame is found.
 * @param checkZero The value to check for zero.
 * @param resultPIndex Reference to the page index if a free frame is found.
 * @param targetFrame The target frame being searched for.
 * @return true if a free frame is found, false otherwise.
 */
bool locateFrame(int currentFrame, int tmp , uint64_t page_index, int depth,
                 uint64_t &arentFrame, uint64_t &pageIndex, uint64_t targetFrame) {
    if (depth == TABLES_DEPTH) {
        return false;
    }

    word_t childFrame;
    PMread(currentFrame * PAGE_SIZE + page_index, &childFrame);
    if (childFrame == (word_t)targetFrame) {
        return false;
    }

    bool foundZero = false;
    for (int i = 0; i < PAGE_SIZE; i++) {
        int nextFrame;
        PMread(childFrame * PAGE_SIZE + i, &nextFrame);
        if (nextFrame != 0) {
            foundZero = true;
            if (locateFrame(childFrame, tmp , i, depth + 1, arentFrame,
                            pageIndex, targetFrame)) {
                return true;
            }
        }
    }

    if (!foundZero) {
        arentFrame = currentFrame;
        pageIndex = page_index;
        return true;
    }
    return false;
}



/**
 * Finds an empty frame in the memory hierarchy.
 *
 * @param depth The current depth in the page table hierarchy.
 * @param zeroChk The value to check for zero.
 * @param frame The current frame being examined.
 * @return The maximum frame number found.
 */
uint64_t findEmptyFrame(int depth, uint64_t frame) {
    if (depth == TABLES_DEPTH) {
        return frame;
    }

    uint64_t maxFrame = frame;
    int res;
    for (int i = 0; i < PAGE_SIZE; i++) {
        PMread(frame * PAGE_SIZE + i, &res);
        if (res != 0) {
            uint64_t currentFrame = findEmptyFrame(depth + 1, res);
            if (currentFrame > maxFrame) {
                maxFrame = currentFrame;
            }
        }
    }
    return maxFrame;
}


/**
 * Calculates the minimum cyclic distance between two page numbers.
 *
 * @param switched The first page number.
 * @param newPage The second page number.
 * @return The minimum cyclic distance.
 */
uint64_t calculateMinDistance(uint64_t swappedPage, uint64_t newNumber) {
    uint64_t distance;
    if (swappedPage > newNumber) {
        distance = swappedPage - newNumber;
    } else {
        distance = newNumber - swappedPage;
    }

    uint64_t min_distance;
    if (distance < (NUM_PAGES - distance)) {
        min_distance = distance;
    } else {
        min_distance = NUM_PAGES - distance;
    }

    return min_distance;
}

/**
 * Updates the maximum result based on the new page distance.
 *
 * @param newPage The new page number.
 * @param swappedPage The swapped page number.
 * @param currentFrame The current frame being examined.
 * @param index The index within the frame.
 * @param maxParent Reference to the maximum parent frame.
 * @param maxIndex Reference to the maximum index.
 * @param maxPage Reference to the maximum page number.
 */
void updateMaxResult(uint64_t newPageNumber, uint64_t swappedPage, uint64_t currentFrame, int index,
                     uint64_t &maxParent, uint64_t &maxIndex, uint64_t &maxPage) {
    uint64_t min_distance = calculateMinDistance(swappedPage, newPageNumber);
    if (min_distance > maxPage) {
        maxPage = newPageNumber;
        maxParent = currentFrame;
        maxIndex = index;
    }
}


/**
 * Locates the maximum leaf node in the memory hierarchy.
 *
 * @param iter The iteration count.
 * @param swapped_page The swapped page number.
 * @param maxParent Reference to the maximum parent frame.
 * @param topPage Reference to the top page number.
 * @param maxIndex Reference to the maximum index.
 * @param currentFrame The current frame being examined.
 * @param depth The current depth in the page table hierarchy.
 * @param pageNum The current page number.
 */
void locateMaxLeaf(int iter, uint64_t swappedPage,
                   uint64_t &maxParent, uint64_t &maxPage,
                   uint64_t &maxIndex, uint64_t currentFrame, uint64_t depth, uint64_t pageNumber) {
    int newFrame=1;
    uint64_t new_page_number;
    for (int i = 0; i < iter; i++) {
        for (int index = 0; index < PAGE_SIZE; index++) {
            int read_value;
            PMread(currentFrame * PAGE_SIZE + index, &read_value);
            if (read_value != 0) {
                new_page_number = (pageNumber << OFFSET_WIDTH) + index;
                if (depth + 1 == TABLES_DEPTH) {
                    updateMaxResult(new_page_number, swappedPage,
                                    currentFrame, index, maxParent, maxIndex, maxPage);
                } else {
                    locateMaxLeaf(iter, swappedPage, maxParent,
                                  maxPage, maxIndex, read_value, depth + 1, new_page_number);
                }
            }
        }
        newFrame++;
    }
}


/**
 * Recursively locates a free frame in the memory hierarchy.
 *
 * @param flag The flag indicating whether to search for a frame.
 * @param currentFrameIndex The current frame index being examined.
 * @param frameFound Reference to the flag indicating whether a frame was found.
 * @param pageIndex The current page index being examined.
 * @return The free frame index.
 */
uint64_t locateFreeFrameRecursive(bool flag, uint64_t currentIndex, bool &frame_found, int pageIndex) {
    if (flag) {
        if (pageIndex >= PAGE_SIZE) {
            return 0;
        }
        int m = 0;
        uint64_t found_page_index = 0, found_parent_frame = 0;
        if (locateFrame(0, 1,pageIndex, 1, found_parent_frame, found_page_index, currentIndex)) {
            frame_found = true;
            int frame_value;
            m++;
            PMread(found_parent_frame * PAGE_SIZE + found_page_index, &frame_value);
            PMwrite(found_parent_frame * PAGE_SIZE + found_page_index, 0);
            return frame_value;
        }
    }
    return locateFreeFrameRecursive(1, currentIndex, frame_found, pageIndex + 1);
}


/**
 * Locates a free frame in the memory hierarchy.
 *
 * @param flag The flag indicating whether to search for a frame.
 * @param originalAddress The original virtual address being translated.
 * @param currenFrameIndex The current frame index being examined.
 * @return The free frame index.
 */
uint64_t locateFreeFrame(int m, uint64_t originalAddress, uint64_t currentIndex) {
    int s =m;
    bool frame_found = false;
    uint64_t free_frame = locateFreeFrameRecursive(1, currentIndex, frame_found, 0);
    if (frame_found) {
        return free_frame;
    }
    int fnd=0;
    uint64_t next_unused_frame = findEmptyFrame(fnd, fnd) + 1;
    if (next_unused_frame < NUM_FRAMES) {
        s++;
        return next_unused_frame;
    }
    int count=0;
    uint64_t max_page_number = 0, parent_frame = 0, page_index = 0;
    locateMaxLeaf(1, originalAddress, parent_frame, max_page_number, page_index, count, count, count);
    int frame;
    PMread(parent_frame * PAGE_SIZE + page_index, &frame);
    PMevict(frame, max_page_number);
    PMwrite(parent_frame * PAGE_SIZE + page_index, 0);
    return frame;

}



/**
 * Helper function for virtual memory access operations (read/write).
 *
 * @param is_write Flag indicating whether the operation is a write.
 * @param value Pointer to the value to be read/written.
 * @param logicAddress The logical address.
 * @param offset The offset within the page.
 * @param layer The current depth in the page table hierarchy.
 * @param numShifted The number of bits shifted for address extraction.
 * @param ShiftingMask The mask used for address extraction.
 * @param currentFrame The current frame being examined.
 * @param lastUsedFrame Reference to the last used frame.
 * @param vm The virtual memory address.
 * @return 1 on success, 0 otherwise.
 */
int VMhelper(bool is_write, word_t* value, uint64_t logicAddress, uint64_t offset, int layer,
             int numShifted, uint64_t ShiftingMask, int currentFrame, int& lastUsedFrame,uint64_t vm ) {
    if (currentFrame > lastUsedFrame) {  // Replacing std::max with an if-statement
        lastUsedFrame = currentFrame;
    }
    if (layer == TABLES_DEPTH) {
        uint64_t physicalAddress = (currentFrame * PAGE_SIZE) + offset;
        PMrestore(currentFrame, logicAddress);
        if (is_write) {
            PMwrite(physicalAddress, *value);
        } else {
            PMread(physicalAddress, value);
        }
        return 1;
    }
    uint64_t address_for_specific_layer = (logicAddress >>
                                                        (numShifted * (TABLES_DEPTH - layer - 1))) & ShiftingMask;
    word_t nextFrame = 0;
    PMread(currentFrame * PAGE_SIZE + address_for_specific_layer, &nextFrame);

    if (nextFrame == 0) {
        int freeFrame = locateFreeFrame(1,logicAddress, currentFrame);
        clearAndInitializeTable(freeFrame);
        PMwrite((currentFrame * PAGE_SIZE )+ address_for_specific_layer, freeFrame);
        nextFrame = freeFrame;
    }
    return VMhelper(is_write, value, logicAddress, offset, layer + 1, numShifted
            , ShiftingMask, nextFrame, lastUsedFrame,vm);
}


/**
 * Helper function for accessing virtual memory (read/write).
 *
 * @param is_write Flag indicating whether the operation is a write.
 * @param virtualAddress The virtual address to be accessed.
 * @param value Pointer to the value to be read/written.
 * @return 1 on success, 0 otherwise.
 */
int VMaccess_helper(bool is_write, uint64_t virtualAddress, word_t* value) {
    if (virtualAddress >= VIRTUAL_MEMORY_SIZE) {
        return 0;
    }

    uint64_t offset, logicAddress;
    extract_address_parts(virtualAddress, offset, logicAddress);
    int numShiftingBits = ((VIRTUAL_ADDRESS_WIDTH - OFFSET_WIDTH) / TABLES_DEPTH);
    uint64_t ShiftingMask = (1ULL << OFFSET_WIDTH) - 1;
    int lastUsedFrame = 0;

    return VMhelper(is_write, value, logicAddress, offset, 0, numShiftingBits, ShiftingMask, 0, lastUsedFrame,virtualAddress);
}

int VMwrite(uint64_t virtualAddress, word_t value) {
    return VMaccess_helper(true, virtualAddress, &value);
}

int VMread(uint64_t virtualAddress, word_t* value) {
    return VMaccess_helper(false, virtualAddress, value);
}
