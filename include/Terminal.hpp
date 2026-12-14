#ifndef TERMINAL_HPP
# define TERMINAL_HPP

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

	inline std::string colorize(const std::string &text,
							   Color,
							   int)
	{
		return text;
	}
}

#endif
