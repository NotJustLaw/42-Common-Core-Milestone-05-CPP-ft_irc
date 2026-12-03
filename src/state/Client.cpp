#include "Client.hpp"

Client::Client(int fd)
	: _fd(fd), _passwordAccepted(false), _registered(false) {}

Client::~Client() {}

int Client::getFd() const
{
	return _fd;
}

const std::string &Client::getNickname() const
{
	return _nickname;
}

const std::string &Client::getUsername() const
{
	return _username;
}

const std::string &Client::getRealname() const
{
	return _realname;
}

const std::string &Client::getHostname() const
{
	return _hostname;
}

const std::string &Client::getInputBuffer() const
{
	return _inputBuffer;
}

const std::string &Client::getOutputBuffer() const
{
	return _outputBuffer;
}

const std::string &Client::getQuitReason() const
{
	return _quitReason;
}

const std::vector<std::string> &Client::getChannels() const
{
	return _channels;
}

bool Client::hasAcceptedPassword() const
{
	return _passwordAccepted;
}

bool Client::isRegistered() const
{
	return _registered;
}

void Client::setNickname(const std::string &nickname)
{
	_nickname = nickname;
}

void Client::setUsername(const std::string &username)
{
	_username = username;
}

void Client::setRealname(const std::string &realname)
{
	_realname = realname;
}

void Client::setHostname(const std::string &hostname)
{
	_hostname = hostname;
}

void Client::setPasswordAccepted(bool accepted)
{
	_passwordAccepted = accepted;
}

void Client::setRegistered(bool registered)
{
	_registered = registered;
}

void Client::setQuitReason(const std::string &reason)
{
	_quitReason = reason;
}

void Client::appendInput(const char *data, std::size_t length)
{
	_inputBuffer.append(data, length);
}

void Client::appendOutput(const std::string &data)
{
	_outputBuffer.append(data);
}

void Client::eraseInput(std::size_t length)
{
	_inputBuffer.erase(0, length);
}

void Client::eraseOutput(std::size_t length)
{
	_outputBuffer.erase(0, length);
}

void Client::joinChannel(const std::string &name)
{
	for (std::vector<std::string>::const_iterator it = _channels.begin();
		 it != _channels.end(); ++it)
	{
		if (*it == name)
			return;
	}
	_channels.push_back(name);
}

void Client::leaveChannel(const std::string &name)
{
	for (std::vector<std::string>::iterator it = _channels.begin();
		 it != _channels.end(); ++it)
	{
		if (*it == name)
		{
			_channels.erase(it);
			return;
		}
	}
}
