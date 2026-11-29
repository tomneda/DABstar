#
/*
 *    Copyright (C) 2016, 2017
 *    Jan van Katwijk (J.vanKatwijk@gmail.com)
 *    Lazy Chair Computing
 *
 *    This file is part of the Qt-DAB program
 *
 *    Qt-DAB is free software; you can redistribute it and/or modify
 *    it under the terms of the GNU General Public License as published by
 *    the Free Software Foundation; either version 2 of the License, or
 *    (at your option) any later version.
 *
 *    Qt-DAB is distributed in the hope that it will be useful,
 *    but WITHOUT ANY WARRANTY; without even the implied warranty of
 *    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *    GNU General Public License for more details.
 *
 *    You should have received a copy of the GNU General Public License
 *    along with DAB-library; if not, write to the Free Software
 *    Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 *	Simple streaming server, for e.g. epg data and tpg data
 */

#include	<stdint.h>
#include	<ringbuffer.h>
#include	<arpa/inet.h>
#include	"tcp_server.h"
#include	<cerrno>
#include	<cstring>
#include	<QDebug>

	tcpServer::tcpServer (i32 port) {
	   buffer	= new RingBuffer<u8> (32 * 32768);
	   connected. store (false);
	   socketDesc	= -1;
	   threadHandle	= std::thread (&tcpServer::run, this, port);
}

	tcpServer::~tcpServer (void) {
	if (running. load()) {
           running. store (false);
	   if (socketDesc != -1) {
	      shutdown (socketDesc, SHUT_RDWR);
	      socketDesc = -1;
	   }
           usleep (1000);
           threadHandle. join();
        }
	delete buffer;
}

void	tcpServer::sendData (const std::span<const u8>& iData) {
	if (connected)
	   buffer -> put_data_into_ring_buffer (iData.data(), (i32)iData.size());
}
#define	BUF_SIZE	1024

void	tcpServer::run (i32 port) {
// Variables for writing a server. 
/*
 *	1. Getting the address data structure.
 *	2. Opening a new socket.
 *	3. Bind to the socket.
 *	4. Listen to the socket. 
 *	5. Accept Connection.
 *	6. Receive Data.
 *	7. Close Connection. 
 */
	i32 client_sock , c /*, read_size*/;
	struct sockaddr_in server , client;

//	Create socket
	socketDesc = socket (AF_INET , SOCK_STREAM , 0);
	if (socketDesc == -1) {
	   qWarning() << "Could not create socket";
	   return;
	}
	qInfo() << "Socket created";
	running. store (true);
//	Prepare the sockaddr_in structure
	server.sin_family = AF_INET;
	server.sin_addr.s_addr = INADDR_ANY;
	server.sin_port = htons (port);
	
//	Bind
	if (bind (socketDesc,
	          (struct sockaddr*)&server , sizeof(server)) < 0) {
//	print the error message
	   qWarning() << "bind failed. Error:" << strerror (errno);
	   return;
	}
	
	qInfo() << "I am now accepting connections ...";
//	Listen
	listen (socketDesc , 3);
	while (running) {
//	Accept a new connection and return back the socket desciptor 
	   c = sizeof(struct sockaddr_in);
     
//	accept connection from an incoming client
	   client_sock = accept (socketDesc, 
	                         (struct sockaddr*)&client,
	                         (socklen_t*)&c);
	   if (client_sock < 0) {
	      qWarning() << "accept failed:" << strerror (errno);
	      return;
	   }
	   qInfo() << "Connection accepted";
	   connected = true;
	   try {
	      u8	localBuffer [BUF_SIZE];
	      i16	amount;
	      i32 status;
	      while (running. load()) {
	         while (running. load() &&
	                 (buffer -> get_ring_buffer_read_available() < BUF_SIZE))
	            usleep (1000);
	         amount = buffer -> get_data_from_ring_buffer (localBuffer, BUF_SIZE);
	         status = send (client_sock, localBuffer, amount ,0);
	         if (status == -1) {
	            throw (22);
	         }
	      }
	   }
	   catch (i32 e) {}
	   connected = false;
	}
	// Close the socket before we finish 
	if (socketDesc != -1)
	   close (socketDesc);	
	qInfo() << "socket is closed now";
}
