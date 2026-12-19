#ifndef CLIENT_HPP
# define CLIENT_HPP

# include <string>
# include <vector>

class Client
{
private:
	int _fd;
	std::string _nickname;
	std::string _username;
	std::string _realname;
	std::string _hostname;
	std::string _inputBuffer;
	std::string _outputBuffer;
	std::string _quitReason;
	std::vector<std::string> _channels;
	bool _passwordAccepted;
	bool _registered;
	bool _disconnectRequested;
	int _blockedOn;
	std::size_t _blockedBytes;

public:
	explicit Client(int fd);
	~Client();

	int getFd() const;
	const std::string &getNickname() const;
	const std::string &getUsername() const;
	const std::string &getRealname() const;
	const std::string &getHostname() const;
	const std::string &getInputBuffer() const;
	const std::string &getOutputBuffer() const;
	const std::string &getQuitReason() const;
	const std::vector<std::string> &getChannels() const;
	bool hasAcceptedPassword() const;
	bool isRegistered() const;
	bool shouldDisconnect() const;
	void requestDisconnect();
	bool canQueueOutput(std::size_t length) const;
	void blockOn(int fd, std::size_t length);
	void unblock();
	int getBlockedOn() const;
	std::size_t getBlockedBytes() const;
	bool isInputPaused() const;

	void setNickname(const std::string &nickname);
	void setUsername(const std::string &username);
	void setRealname(const std::string &realname);
	void setHostname(const std::string &hostname);
	void setPasswordAccepted(bool accepted);
	void setRegistered(bool registered);
	void setQuitReason(const std::string &reason);

	void appendInput(const char *data, std::size_t length);
	void appendOutput(const std::string &data);
	void eraseInput(std::size_t length);
	void eraseOutput(std::size_t length);

	void joinChannel(const std::string &name);
	void leaveChannel(const std::string &name);
};

#endif
