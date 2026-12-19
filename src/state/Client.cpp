#include "Client.hpp"

#include <new>

Client::Client(int fd)
	: _fd(fd), _passwordAccepted(false), _registered(false),
	  _disconnectRequested(false), _blockedOn(-1), _blockedBytes(0) {}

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

bool Client::shouldDisconnect() const
{
	return _disconnectRequested;
}

void Client::requestDisconnect()
{
	_disconnectRequested = true;
}

bool Client::canQueueOutput(std::size_t length) const
{
	return length <= 64 * 1024 - _outputBuffer.size();
}

void Client::blockOn(int fd, std::size_t length)
{
	_blockedOn = fd;
	_blockedBytes = length;
}

void Client::unblock() { _blockedOn = -1; _blockedBytes = 0; }
int Client::getBlockedOn() const { return _blockedOn; }
std::size_t Client::getBlockedBytes() const { return _blockedBytes; }
bool Client::isInputPaused() const { return _blockedOn >= 0; }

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
	if (_disconnectRequested)
		return;
	if (!canQueueOutput(data.size()))
	{
		requestDisconnect();
		return;
	}
	try
	{
		_outputBuffer.append(data);
	}
	catch (const std::bad_alloc &)
	{
		requestDisconnect();
	}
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
