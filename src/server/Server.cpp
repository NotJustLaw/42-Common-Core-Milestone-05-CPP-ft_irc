#include "Server.hpp"
#include "Terminal.hpp"

#include <iostream>
#include <stdexcept>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <csignal>
#include <new>
#include <set>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>

static std::string systemErrorMessage(const std::string &operation)
{
	int errorNumber = errno;
	return operation + ": " + std::strerror(errorNumber);
}

volatile sig_atomic_t Server::_signalReceived = 0;

void Server::handleSignal(int)
{
	_signalReceived = true;
}

Server::Server(int port, const std::string &password)
	: _port(port),
	  _serverFd(-1),
	  isRunning(false),
	  _password(password)
{}

Server::~Server()
{
	for (std::map<int, Client *>::iterator it = _clients.begin();
		 it != _clients.end(); ++it)
	{
		close(it->first);
		delete it->second;
	}
	_clients.clear();

	for (std::map<std::string, Channel *>::iterator it = _channels.begin();
		 it != _channels.end(); ++it)
		delete it->second;
	_channels.clear();

	if (_serverFd != -1)
		close(_serverFd);
}

void Server::start()
{
	_signalReceived = false;

	struct sigaction sigIntAction;
	std::memset(&sigIntAction, 0, sizeof(sigIntAction));
	sigIntAction.sa_handler = Server::handleSignal;
	sigemptyset(&sigIntAction.sa_mask);

	struct sigaction sigTermAction;
	std::memset(&sigTermAction, 0, sizeof(sigTermAction));
	sigTermAction.sa_handler = Server::handleSignal;
	sigemptyset(&sigTermAction.sa_mask);

	struct sigaction sigPipeAction;
	std::memset(&sigPipeAction, 0, sizeof(sigPipeAction));
	sigPipeAction.sa_handler = SIG_IGN;
	sigemptyset(&sigPipeAction.sa_mask);

	if (sigaction(SIGINT, &sigIntAction, NULL) == -1)
		throw std::runtime_error(systemErrorMessage("SIGINT setup failed"));
	if (sigaction(SIGTERM, &sigTermAction, NULL) == -1)
		throw std::runtime_error(systemErrorMessage("SIGTERM setup failed"));
	if (sigaction(SIGPIPE, &sigPipeAction, NULL) == -1)
		throw std::runtime_error(systemErrorMessage("SIGPIPE setup failed"));

	_serverFd = socket(AF_INET, SOCK_STREAM, 0);
	if (_serverFd == -1)
		throw std::runtime_error(systemErrorMessage("socket creation failed"));

	int enable = 1;
	if (setsockopt(_serverFd, SOL_SOCKET, SO_REUSEADDR,
				   &enable, sizeof(enable)) == -1)
		throw std::runtime_error(systemErrorMessage("socket configuration failed"));

	if (fcntl(_serverFd, F_SETFL, O_NONBLOCK) == -1)
		throw std::runtime_error(systemErrorMessage("listener setup failed"));

	struct sockaddr_in address;
	std::memset(&address, 0, sizeof(address));
	address.sin_family = AF_INET;
	address.sin_addr.s_addr = htonl(INADDR_ANY); //This doesnt limit our IRC server to just 127.0.0.1
	address.sin_port = htons(_port);

	if (bind(_serverFd, reinterpret_cast<struct sockaddr *>(&address),
			 sizeof(address)) == -1)
		throw std::runtime_error(systemErrorMessage("bind failed"));

	socklen_t addressLength = sizeof(address);
	if (getsockname(_serverFd, reinterpret_cast<struct sockaddr *>(&address),
					&addressLength) == -1)
		throw std::runtime_error(systemErrorMessage("socket address lookup failed"));
	_port = ntohs(address.sin_port);

	if (listen(_serverFd, SOMAXCONN) == -1)
		throw std::runtime_error(systemErrorMessage("listen failed"));

	std::cout << Terminal::colorize("[ READY ]", Terminal::GREEN, STDOUT_FILENO)
		<< " IRC server listening on port " << _port
		<< ". Press Ctrl+C to stop." << std::endl;
	isRunning = true;
	run();
	std::cout << Terminal::colorize("[ STOPPED ]", Terminal::YELLOW,
									STDOUT_FILENO)
		<< " IRC server stopped." << std::endl;
}

void Server::acceptClient(std::vector<struct pollfd> &pollFds)
{
	int clientFd = accept(_serverFd, NULL, NULL);
	if (clientFd == -1)
		return;

	if (fcntl(clientFd, F_SETFL, O_NONBLOCK) == -1)
	{
		close(clientFd);
		return;
	}

	Client *clientState = NULL;
	try
	{
		clientState = new Client(clientFd);
		_clients.insert(std::make_pair(clientFd, clientState));

		struct pollfd client;
		client.fd = clientFd;
		client.events = POLLIN;
		client.revents = 0;
		pollFds.push_back(client);
	}
	catch (const std::bad_alloc &)
	{
		_clients.erase(clientFd);
		delete clientState;
		close(clientFd);
	}
}

void Server::updateClientPollEvents(std::vector<struct pollfd> &pollFds)
{
	std::size_t i = 1;
	while (i < pollFds.size())
	{
		std::map<int, Client *>::iterator clientIt =
			_clients.find(pollFds[i].fd);
		if (clientIt == _clients.end() || clientIt->second->shouldDisconnect())
		{
			removeClient(i, pollFds, pollFds[i].fd);
			i = 1; // Cleanup may request another client's disconnection.
			continue;
		}

		Client &client = *clientIt->second;
		bool remove = false;
		try
		{
			if (client.getBlockedOn() >= 0)
			{
				std::map<int, Client *>::iterator target =
					_clients.find(client.getBlockedOn());
				if (target == _clients.end()
					|| target->second->canQueueOutput(client.getBlockedBytes()))
					client.unblock();
			}
			if (!client.isInputPaused())
				remove = processReceivedLines(client, i, pollFds);
		}
		catch (const std::bad_alloc &)
		{
			remove = true;
		}
		if (remove || client.shouldDisconnect())
		{
			removeClient(i, pollFds, pollFds[i].fd);
			i = 1;
			continue;
		}
		++i;
	}
	// Retried commands may have queued output for an earlier client in the vector.
	for (i = 1; i < pollFds.size(); ++i)
	{
		Client &client = *_clients.find(pollFds[i].fd)->second;
		pollFds[i].events = client.isInputPaused() ? 0 : POLLIN;
		if (!client.getOutputBuffer().empty())
			pollFds[i].events |= POLLOUT;
	}
}

bool Server::handleClientOutput(std::size_t index,
								std::vector<struct pollfd> &pollFds,
								int clientFd)
{
	std::map<int, Client *>::iterator clientIt = _clients.find(clientFd);
	if (clientIt == _clients.end())
		return true;

	Client *clientState = clientIt->second;
	const std::string &output = clientState->getOutputBuffer();
	if (output.empty())
	{
		pollFds[index].events &= ~POLLOUT;
		return false;
	}

	ssize_t sent = send(clientFd, output.c_str(), output.size(), 0);
	if (sent > 0)
	{
		clientState->eraseOutput(static_cast<std::size_t>(sent));
		if (clientState->getOutputBuffer().empty())
			pollFds[index].events &= ~POLLOUT;
		return false;
	}
	if (sent == 0)
		return true;
	return false;
}

bool Server::processReceivedLines(Client &client,
								  std::size_t pollIndex,
								  std::vector<struct pollfd> &pollFds)
{
	std::string pending = client.getInputBuffer();
	std::string::size_type end;
	bool removeClient = false;

	while (!client.isInputPaused()
		&& (end = pending.find("\r\n")) != std::string::npos)
	{
		if (end > 510)
			return true;

		std::string line = pending.substr(0, end);
		if (!line.empty())
		{
			if (line.find_first_of("\r\n") != std::string::npos
				|| line.find('\0') != std::string::npos)
				return true;
			if (processLine(client, line) || client.shouldDisconnect())
				return true;
			if (client.getBlockedOn() >= 0)
				return false; // Retry this complete line after its recipient drains.
			if (!client.getOutputBuffer().empty())
				pollFds[pollIndex].events |= POLLOUT;
		}
		pending.erase(0, end + 2);
		client.eraseInput(end + 2);
	}
	if (client.isInputPaused())
		return false;

	pending = client.getInputBuffer();
	if (!removeClient
		&& (pending.size() > 511
			|| (pending.size() == 511 && pending[510] != '\r')))
		removeClient = true;
	return removeClient;
}

bool Server::handleClientReceive(std::size_t index,
								 std::vector<struct pollfd> &pollFds,
								 int clientFd,
								 short events)
{
	char buffer[512];
	ssize_t received = recv(clientFd, buffer, sizeof(buffer), 0);

	if (received > 0)
	{
		std::map<int, Client *>::iterator clientIt =
			_clients.find(clientFd);
		if (clientIt == _clients.end())
			return true;

		Client *clientState = clientIt->second;
		clientState->appendInput(buffer, received);
		bool removeClient =
			processReceivedLines(*clientState, index, pollFds);
		if ((events & POLLHUP) != 0)
			removeClient = true;
		return removeClient;
	}
	if (received == 0)
		return true;
	if ((events & POLLHUP) != 0)
		return true;
	return false;
}

void Server::removeClient(std::size_t index,
						  std::vector<struct pollfd> &pollFds,
						  int clientFd)
{
	std::map<int, Client *>::iterator clientIt = _clients.find(clientFd);
	if (clientIt != _clients.end())
	{
		Client *client = clientIt->second;
		try
		{
			if (!client->getNickname().empty())
			{
				std::string reason = client->getQuitReason();
				if (reason.empty())
					reason = "Client Quit";
				std::string message = ":" + clientPrefix(*client)
					+ " QUIT :" + reason + "\r\n";
				std::set<int> recipients;
				recipients.insert(clientFd);
				const std::vector<std::string> &channels = client->getChannels();
				for (std::vector<std::string>::const_iterator name = channels.begin();
					 name != channels.end(); ++name)
				{
					Channel *channel = findChannel(*name);
					if (channel == NULL)
						continue;
					const std::vector<int> &members = channel->getMembers();
					for (std::vector<int>::const_iterator member = members.begin();
						 member != members.end(); ++member)
					{
						std::map<int, Client *>::iterator target = _clients.find(*member);
						if (target != _clients.end() && recipients.insert(*member).second)
							sendTo(*target->second, message);
					}
				}
			}
		}
		catch (const std::bad_alloc &)
		{
			// Always release state, even if a QUIT notification cannot be built.
		}

		for (std::map<std::string, Channel *>::iterator channelIt =
			 _channels.begin(); channelIt != _channels.end();)
		{
			Channel *channel = channelIt->second;
			channel->removeMember(clientFd);
			channel->removeInvitation(clientFd);
			if (channel->getMembers().empty())
			{
				delete channel;
				_channels.erase(channelIt++);
			}
			else
				++channelIt;
		}

		close(clientFd);
		delete clientIt->second;
		_clients.erase(clientIt);
	}
	else
		close(clientFd);
	pollFds.erase(pollFds.begin() + index);
}

void Server::run()
{
	std::vector<struct pollfd> pollFds;
	struct pollfd listener;
	listener.fd = _serverFd;
	listener.events = POLLIN;
	listener.revents = 0;
	pollFds.push_back(listener);

	while (isRunning && !_signalReceived)
	{
		// A finite wait also handles a stop signal arriving just before poll().
		int ready = poll(&pollFds[0], pollFds.size(), 1000);
		if (ready == -1)
		{
			if (_signalReceived)
				break;
			throw std::runtime_error(systemErrorMessage("poll failed"));
		}

		if (pollFds[0].revents & POLLIN)
			acceptClient(pollFds);

		std::size_t i = 1;
		while (i < pollFds.size())
		{
			int clientFd = pollFds[i].fd;
			short events = pollFds[i].revents;
			bool removeClient = (events & (POLLERR | POLLNVAL)) != 0;

			try
			{
				std::map<int, Client *>::iterator client = _clients.find(clientFd);
				if (client == _clients.end() || client->second->shouldDisconnect())
					removeClient = true;
				if (!removeClient && (events & POLLOUT) != 0)
					removeClient = handleClientOutput(i, pollFds, clientFd);
				if (!removeClient && client->second->isInputPaused())
					removeClient = (events & POLLHUP) != 0;
				else if (!removeClient && (events & (POLLIN | POLLHUP)))
					removeClient = handleClientReceive(i, pollFds, clientFd, events);
			}
			catch (const std::bad_alloc &)
			{
				removeClient = true;
			}

			if (removeClient)
				this->removeClient(i, pollFds, clientFd);
			else
				++i;
		}
		updateClientPollEvents(pollFds);
	}
	isRunning = false;
}
