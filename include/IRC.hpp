/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   IRC.hpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: pde-alme <pde-alme@student.42lisboa.com>   +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/10/06 20:33:40 by pde-alme          #+#    #+#             */
/*   Updated: 2026/10/06 20:50:33 by pde-alme         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef IRC_HPP
# define IRC_HPP

# include <string>

# define PWD_MAX_CHARS 512

typedef struct  s_cred
{
    unsigned short  port;
    std::string     pass_str;
}   t_cred;

#endif
