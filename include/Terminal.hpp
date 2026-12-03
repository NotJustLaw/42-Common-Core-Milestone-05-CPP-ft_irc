#ifndef TERMINAL_HPP
# define TERMINAL_HPP

# include <cstdlib>
# include <string>
# include <unistd.h>

namespace Terminal
{
	enum Color
	{
		RED,
		GREEN,
		CYAN,
		YELLOW
	};

	inline const char *colorCode(Color color)
	{
		switch (color)
		{
			case RED: return "\033[31m";
			case GREEN: return "\033[32m";
			case CYAN: return "\033[36m";
			case YELLOW: return "\033[33m";
		}
		return "";
	}

	inline std::string colorize(const std::string &text,
							   Color color,
							   int fileDescriptor)
	{
		if (std::getenv("NO_COLOR") != NULL || !isatty(fileDescriptor))
			return text;
		return std::string(colorCode(color)) + text + "\033[0m";
	}
}

#endif
