
#include <chrono>
TEST(RZipTest, SyntheticTiming)
{
	std::vector<u8> input(28_MB + 137), output(input.size()), bytes;
	for (size_t i = 0; i < input.size(); i++)
		input[i] = (u8)((i * 13 + (i >> 13) + (i >> 20)) & 255);
	RZipFile writer;
	ASSERT_TRUE(writer.Open(new MemoryFile(bytes), true));
	ASSERT_EQ(writer.Write(input.data(), input.size()), input.size());
	writer.Close();
	for (int i = 0; i < 13; ++i)
	{
		RZipFile reader;
		ASSERT_TRUE(reader.Open(new MemoryFile(bytes), false));
		const auto start = std::chrono::steady_clock::now();
		const auto n = reader.Read(output.data(), output.size());
		const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
		ASSERT_EQ(n, input.size());
		ASSERT_EQ(input, output);
		std::printf("RZIP_TIME %d %lld\n", i, (long long)us);
	}
}
