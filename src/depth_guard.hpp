#pragma once
#include <cstddef>
#include <stdexcept>

// The parser and evaluator are recursive, so source that nests too deeply (or a
// function that never stops calling itself) would overflow the C++ stack and
// kill the process. Each recursive step holds one of these: past the limit it
// throws a normal error, which the REPL can report and carry on from.
class DepthGuard{

private:

		std::size_t& depth;

public:

		DepthGuard(std::size_t& depth, std::size_t limit, const char* message):depth(depth)
		{
				if (depth >= limit){
						throw std::runtime_error(message);
				}
				++depth;
		}

		~DepthGuard()
		{
				--depth;
		}

		DepthGuard(const DepthGuard&) = delete;
		DepthGuard& operator=(const DepthGuard&) = delete;
};
