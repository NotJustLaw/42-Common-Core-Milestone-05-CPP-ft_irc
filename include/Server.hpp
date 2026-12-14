/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Server.hpp                                         :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: law <law@student.42.fr>                    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/06 13:49:38 by notjustlaw        #+#    #+#             */
/*   Updated: 2026/11/02 11:09:03 by law              ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef SERVER_HPP
# define SERVER_HPP

# include <string>
# include <map>
# include <vector>
# include <poll.h>
# include "Client.hpp"
# include "Channel.hpp"

class Server {
private:
	int _port;		// Where we want to listen.
	int _serverFd;	// The socket given by linux.
	bool isRunning;
	std::string _password;
	std::map<int, Client *> _clients;
	std::map<std::string, Channel *> _channels;
	static bool _signalReceived;

	void acceptClient(std::vector<struct pollfd> &pollFds);
	void updateClientPollEvents(std::vector<struct pollfd> &pollFds);
	bool handleClientOutput(std::size_t index,
							std::vector<struct pollfd> &pollFds,
							int clientFd);
	bool handleClientReceive(std::size_t index,
							 std::vector<struct pollfd> &pollFds,
							 int clientFd,
							 short events);
	bool processReceivedLines(Client &client,
							  std::size_t pollIndex,
							  std::vector<struct pollfd> &pollFds);
	void removeClient(std::size_t index,
					  std::vector<struct pollfd> &pollFds,
					  int clientFd);

	bool processLine(Client &client, const std::string &line);
	void handlePass(Client &client, const std::vector<std::string> &args);
	void handleNick(Client &client, const std::vector<std::string> &args);
	void handleUser(Client &client, const std::vector<std::string> &args);
	void handlePing(Client &client, const std::vector<std::string> &args);
	void handleJoin(Client &client, const std::vector<std::string> &args);
	void handlePart(Client &client, const std::vector<std::string> &args);
	void handlePrivmsg(Client &client, const std::vector<std::string> &args);
	void handleKick(Client &client, const std::vector<std::string> &args);
	void handleInvite(Client &client, const std::vector<std::string> &args);
	void handleTopic(Client &client, const std::vector<std::string> &args);
	void handleMode(Client &client, const std::vector<std::string> &args);
	bool handleQuit(Client &client, const std::vector<std::string> &args);
	void tryRegister(Client &client);
	bool nicknameExists(const std::string &nickname) const;
	bool sameIrcName(const std::string &left, const std::string &right) const;
	bool validNickname(const std::string &nickname) const;
	void sendTo(Client &client, const std::string &message);
	std::string nicknameOrAsterisk(const Client &client) const;
	std::string clientPrefix(const Client &client) const;
	Client *findClientByNickname(const std::string &nickname);
	Channel *findChannel(const std::string &name);
	void sendToChannel(Channel &channel, const std::string &message, int excludeFd);
	std::vector<std::string> splitList(const std::string &value) const;
	static void handleSignal(int signal);

public:
	Server(int port, const std::string &password);
	~Server();

	void start();
	void run();
};

#endif
