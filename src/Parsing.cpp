#include "Parsing.hpp"
#include "Terminal.hpp"

#include <cctype>
#include <iostream>
#include <memory>

const char *Parsing::InvalidArgsException::what(void) const throw()
{
	return "Expected a port and password. Run with --help for usage.";
}

const char *Parsing::InvalidPortException::what(void) const throw()
{
	return "Port must be a decimal number from 0 to 65535.";
}

const char *Parsing::InvalidPassException::what(void) const throw()
{
	return "Password must contain 1 to 505 non-whitespace characters.";
}

Parsing::Parsing() {}

Parsing::~Parsing() {}

bool Parsing::isHelpRequest(int argc, char **argv)
{
	return (argc == 2
		&& (std::string(argv[1]) == "-h"
			|| std::string(argv[1]) == "--help"));
}

void Parsing::printUsage()
{
	std::cout << Terminal::colorize("USAGE", Terminal::CYAN, STDOUT_FILENO)
		<< ": ./ircserv <port> <password>\n"
		<< "Run `make test` to execute the local socket tests.\n";
}

void Parsing::countArgs(int argc) throw(InvalidArgsException)
{
	if (argc != 3)
		throw InvalidArgsException();
}

void Parsing::checkPort(char **argv)
{
	std::string port(argv[1]);
	if (port.empty() || port.length() > 18)
		throw InvalidPortException();

	for (std::string::const_iterator it = port.begin(); it != port.end(); ++it)
	{
		if (!std::isdigit(static_cast<unsigned char>(*it)))
			throw InvalidPortException();
	}

	long portNumber = std::strtol(argv[1], NULL, 10);
	if (portNumber > 65535)
		throw InvalidPortException();
}

void Parsing::checkPass(char **argv)
{
	std::string password(argv[2]);
	if (password.empty() || password.length() > PWD_MAX_CHARS)
		throw InvalidPassException();

	for (std::string::const_iterator it = password.begin();
		 it != password.end(); ++it)
	{
		if (std::isspace(static_cast<unsigned char>(*it)))
			throw InvalidPassException();
	}
}

t_cred *Parsing::buildCred(char **argv) throw(std::bad_alloc)
{
	std::auto_ptr<t_cred> credentials(new t_cred());
	credentials->port = static_cast<unsigned short>(
		std::strtol(argv[1], NULL, 10));
	credentials->pass_str = argv[2];
	return credentials.release();
}

t_cred *Parsing::parse(int argc, char **argv)
{
	try
	{
		countArgs(argc);
		checkPort(argv);
		checkPass(argv);
		return buildCred(argv);
	}
	catch (const std::bad_alloc &)
	{
		std::cerr << "ERROR: Not enough memory\n";
		return NULL;
	}
	catch (const std::exception &error)
	{
		std::cerr << Terminal::colorize("ERROR", Terminal::RED, STDERR_FILENO)
			<< ": " << error.what() << std::endl;
		return NULL;
	}
}
