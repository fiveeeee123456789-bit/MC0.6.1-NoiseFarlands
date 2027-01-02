#include "RegionFile.h"
#include "../../../platform/log.h"
#include <cstring>
#include <cerrno>

RegionFile::RegionFile(const std::string& filePath)
    : m_filePath(filePath), m_file(nullptr) {
    memset(m_chunks, 0, sizeof(m_chunks));
}

RegionFile::~RegionFile() {
    close();
}

bool RegionFile::open() {
    close();
    m_freeSectors.clear();
    memset(m_chunks, 0, sizeof(m_chunks));
    m_file = fopen(m_filePath.c_str(), "r+b");
    if (m_file && loadOffsetTable()) return true;

    // 不存在，或连偏移表都没写完（创建时被杀）：重新初始化
    if (m_file) fclose(m_file);
    m_file = fopen(m_filePath.c_str(), "w+b");
    if (!m_file) {
        LOGE("Failed to create region file: %s", m_filePath.c_str());
        return false;
    }
    memset(m_chunks, 0, sizeof(m_chunks));
    m_freeSectors[0] = false;
    m_freeSectors[1] = false;
    if (!saveOffsetTable()) return false;
    fflush(m_file);
    return true;
}

void RegionFile::close() {
    if (m_file) {
        fclose(m_file);
        m_file = nullptr;
    }
}

bool RegionFile::loadOffsetTable() {
    const int N = CHUNKS_PER_REGION * CHUNKS_PER_REGION;
    uint32_t table[N];
    fseek(m_file, 0, SEEK_SET);
    if (fread(table, sizeof(uint32_t), N, m_file) != (size_t)N) return false;

    m_freeSectors[0] = false;
    m_freeSectors[1] = false;
    for (int x = 0; x < CHUNKS_PER_REGION; x++) {
        for (int z = 0; z < CHUNKS_PER_REGION; z++) {
            const uint32_t start = table[x + z * CHUNKS_PER_REGION] >> 8;
            if (start < 2) continue;
            // 表里的扇区数在旧版本中写错过，一律以区块头记录的长度为准
            uint32_t total = 0;
            fseek(m_file, (long)start * SECTOR_SIZE, SEEK_SET);
            if (fread(&total, sizeof(total), 1, m_file) != 1) continue;
            if (total < sizeof(uint32_t) || total > (uint32_t)SECTOR_SIZE * 255) continue;
            m_chunks[x][z].sectorStart = start;
            m_chunks[x][z].sizeBytes = total - sizeof(uint32_t);
            for (uint32_t i = 0; i < sectorsFor(m_chunks[x][z].sizeBytes); ++i)
                m_freeSectors[start + i] = false;
        }
    }
    // 其余已有扇区可以复用
    fseek(m_file, 0, SEEK_END);
    const uint32_t sectors = (uint32_t)((ftell(m_file) + SECTOR_SIZE - 1) / SECTOR_SIZE);
    for (uint32_t i = 2; i < sectors; ++i)
        if (m_freeSectors.find(i) == m_freeSectors.end()) m_freeSectors[i] = true;
    return true;
}

bool RegionFile::saveOffsetTable() {
    const int N = CHUNKS_PER_REGION * CHUNKS_PER_REGION;
    uint32_t table[N];
    memset(table, 0, sizeof(table));
    for (int x = 0; x < CHUNKS_PER_REGION; x++)
        for (int z = 0; z < CHUNKS_PER_REGION; z++) {
            const ChunkInfo& info = m_chunks[x][z];
            if (info.sectorStart == 0) continue;
            table[x + z * CHUNKS_PER_REGION] = (info.sectorStart << 8) | (sectorsFor(info.sizeBytes) & 0xFF);
        }
    fseek(m_file, 0, SEEK_SET);
    return fwrite(table, sizeof(uint32_t), N, m_file) == (size_t)N;
}

bool RegionFile::readChunk(int localX, int localZ, RakNet::BitStream** outData) {
    if (localX < 0 || localX >= CHUNKS_PER_REGION || localZ < 0 || localZ >= CHUNKS_PER_REGION) {
        return false;
    }
    ChunkInfo& info = m_chunks[localX][localZ];
    if (info.sectorStart == 0) {
        return false; // 区块不存在
    }

    fseek(m_file, info.sectorStart * SECTOR_SIZE, SEEK_SET);
    uint32_t totalSize;
    if (fread(&totalSize, sizeof(uint32_t), 1, m_file) != 1) {
        return false;
    }
    if (totalSize < sizeof(uint32_t) || totalSize > SECTOR_SIZE * 255) {
        LOGE("Invalid chunk size: %u", totalSize);
        return false;
    }
    uint32_t dataSize = totalSize - sizeof(uint32_t);
    unsigned char* buffer = new unsigned char[dataSize];
    if (fread(buffer, 1, dataSize, m_file) != dataSize) {
        delete[] buffer;
        return false;
    }
    *outData = new RakNet::BitStream(buffer, dataSize, false);
    info.sizeBytes = dataSize; // 更新缓存大小
    return true;
}

bool RegionFile::writeChunk(int localX, int localZ, RakNet::BitStream& data) {
    if (localX < 0 || localX >= CHUNKS_PER_REGION || localZ < 0 || localZ >= CHUNKS_PER_REGION) {
        return false;
    }

    uint32_t dataSize = data.GetNumberOfBytesUsed();
    uint32_t totalSize = dataSize + sizeof(uint32_t);
    uint32_t sectorsNeeded = (totalSize + SECTOR_SIZE - 1) / SECTOR_SIZE;

    ChunkInfo& info = m_chunks[localX][localZ];
    // 写时复制：新数据落盘并更新偏移表之后，才释放旧扇区
    const ChunkInfo old = info;
    // 分配新扇区
    uint32_t newSector = allocateSectors(sectorsNeeded);
    if (newSector == 0) {
        LOGE("Failed to allocate %u sectors for chunk (%d,%d)", sectorsNeeded, localX, localZ);
        return false;
    }

    info.sectorStart = newSector;
    info.sizeBytes = dataSize;

    // 写入数据
    fseek(m_file, newSector * SECTOR_SIZE, SEEK_SET);
    if (fwrite(&totalSize, sizeof(uint32_t), 1, m_file) != 1) {
        return false;
    }
    if (fwrite(data.GetData(), 1, dataSize, m_file) != dataSize) {
        return false;
    }
    // 填充剩余扇区（可选）
    uint32_t written = sizeof(uint32_t) + dataSize;
    uint32_t padding = sectorsNeeded * SECTOR_SIZE - written;
    if (padding > 0) {
        unsigned char zero[4096] = {0};
        fwrite(zero, 1, padding, m_file);
    }
    fflush(m_file);

    if (!saveOffsetTable() || fflush(m_file) != 0) return false;
    if (old.sectorStart != 0) freeSectors(old.sectorStart, sectorsFor(old.sizeBytes));
    return true;
}

uint32_t RegionFile::allocateSectors(uint32_t sectorsNeeded) {
    // 寻找连续空闲扇区
    uint32_t start = 2; // 从扇区 2 开始（0,1 被偏移表占用）
    uint32_t consecutive = 0;
    while (true) {
        if (m_freeSectors.find(start + consecutive) == m_freeSectors.end() || m_freeSectors[start + consecutive]) {
            consecutive++;
            if (consecutive == sectorsNeeded) {
                // 找到，标记为已用
                for (uint32_t i = 0; i < sectorsNeeded; i++) {
                    m_freeSectors[start + i] = false;
                }
                return start;
            }
        } else {
            // 不连续，跳到下一个扇区
            start = start + consecutive + 1;
            consecutive = 0;
        }
        // 防止无限循环（实际不会，因为文件可以扩展）
        if (start > 1000000) break;
    }

    // 没有足够连续空间，扩展文件
    fseek(m_file, 0, SEEK_END);
    long fileSize = ftell(m_file);
    start = (fileSize + SECTOR_SIZE - 1) / SECTOR_SIZE;
    for (uint32_t i = 0; i < sectorsNeeded; i++) {
        m_freeSectors[start + i] = false;
    }
    return start;
}

void RegionFile::freeSectors(uint32_t startSector, uint32_t sectorCount) {
    for (uint32_t i = 0; i < sectorCount; i++) {
        m_freeSectors[startSector + i] = true;
    }
}
