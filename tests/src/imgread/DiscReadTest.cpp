#include "gtest/gtest.h"
#include "imgread/common.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <future>
#include <thread>

namespace {

class ConcurrentTrack : public TrackFile
{
public:
	bool Read(u32 fad, u8 *dst, SectorFormat *format, u8 *, SubcodeFormat *) override
	{
		if (activeReaders.fetch_add(1) != 0)
			overlapped = true;
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		std::memset(dst, fad, 2048);
		*format = SECFMT_2048_MODE1;
		--activeReaders;
		return true;
	}

	std::atomic<bool> overlapped{false};

private:
	std::atomic<int> activeReaders{0};
};

class RawSubcodeTrack : public TrackFile
{
public:
	bool Read(u32 fad, u8 *dst, SectorFormat *format, u8 *, SubcodeFormat *) override
	{
		std::memset(dst, 0, 2352);
		dst[15] = 1;
		if (fad == 150)
		{
			std::memset(dst + 2352, 0x93, 96);
			*format = SECFMT_2448_MODE2;
		}
		else
			*format = SECFMT_2352;
		return true;
	}
};

}

TEST(DiscReadTest, SerializesAllReadersOfTheSameDisc)
{
	Disc disk;
	auto *track = new ConcurrentTrack;
	disk.tracks.emplace_back().file = track;
	std::promise<void> start;
	const auto ready = start.get_future().share();
	std::array<std::thread, 4> readers;
	for (u32 i = 0; i < readers.size(); ++i)
		readers[i] = std::thread([&, i] {
			ready.wait();
			std::array<u8, 2048> data;
			for (int j = 0; j < 16; ++j)
				disk.ReadSectors(150 + i, 1, data.data(), data.size());
		});
	start.set_value();
	for (auto &reader : readers)
		reader.join();

	EXPECT_FALSE(track->overlapped);
}

TEST(DiscReadTest, ReturnsSubchannelDataOnlyToItsCaller)
{
	Disc disk;
	disk.tracks.emplace_back().file = new RawSubcodeTrack;
	std::array<u8, 2048> data;
	std::array<u8, 96> subq{}, driveBefore, driveAfter, expected;
	libGDR_ReadSubChannel(driveBefore.data(), driveBefore.size());

	ASSERT_EQ(1u, disk.ReadSectors(150, 1, data.data(), data.size(), false, nullptr, subq.data()));
	expected.fill(0x93);
	EXPECT_EQ(expected, subq);
	libGDR_ReadSubChannel(driveAfter.data(), driveAfter.size());
	EXPECT_EQ(driveBefore, driveAfter);

	ASSERT_EQ(1u, disk.ReadSectors(151, 1, data.data(), data.size(), false, nullptr, subq.data()));
	expected.fill(0);
	EXPECT_EQ(expected, subq);
}
