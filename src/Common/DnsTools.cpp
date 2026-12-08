// Copyright (c) 2017-2018, Karbo developers
//
// This file is part of Karbo.
//
// Karbo is free software: you can redistribute it and/or modify
// it under the terms of the GNU Lesser General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// Karbo is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU Lesser General Public License for more details.
//
// You should have received a copy of the GNU Lesser General Public License
// along with Karbo. If not, see <http://www.gnu.org/licenses/>.

#include "DnsTools.h"

#include <cstring>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#if defined(HAVE_UNBOUND) && !defined(__ANDROID__)
#include <unbound.h>
#endif
#ifdef _WIN32
#include <Windows.h>
#include <Rpc.h>
#include <windns.h>
#else
#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/nameser.h>
#include <netdb.h>
#include <netinet/in.h>
#include <resolv.h>
#include <unistd.h>
#endif

namespace common {

#ifndef __ANDROID__

	bool fetch_dns_txt(const std::string domain, std::vector<std::string>&records) {

#ifdef _WIN32
		using namespace std;

#pragma comment(lib, "Ws2_32.lib")
#pragma comment(lib, "Dnsapi.lib")

		PDNS_RECORD pDnsRecord;          //Pointer to DNS_RECORD structure.

		{
			WORD type = DNS_TYPE_TEXT;

			if (0 != DnsQuery_A(domain.c_str(), type, DNS_QUERY_BYPASS_CACHE, NULL, &pDnsRecord, NULL))
			{
				//cerr << "<< Dnstools.cpp << Error connecting to '" << domain << "'" << endl;
				return false;
			}
		}

		PDNS_RECORD it;
		map<WORD, function<void(void)>> callbacks;

		callbacks[DNS_TYPE_TEXT] = [&it, &records](void) -> void {
			std::stringstream stream;
			for (DWORD i = 0; i < it->Data.TXT.dwStringCount; i++) {
				stream << RPC_CSTR(it->Data.TXT.pStringArray[i]) << endl;;
			}
			records.push_back(stream.str());
		};

		for (it = pDnsRecord; it != NULL; it = it->pNext) {
			if (callbacks.count(it->wType)) {
				callbacks[it->wType]();
			}
		}
		DnsRecordListFree(pDnsRecord, DnsFreeRecordListDeep);
#else
		using namespace std;

		res_init();
		ns_msg nsMsg;
		int response;
		unsigned char query_buffer[4096];
		{
			ns_type type = ns_t_txt;

			const char * c_domain = (domain).c_str();
			response = res_query(c_domain, 1, type, query_buffer, sizeof(query_buffer));

			if (response < 0)
				return false;
		}

		ns_initparse(query_buffer, response, &nsMsg);

		map<ns_type, function<void(const ns_rr &rr)>> callbacks;

		callbacks[ns_t_txt] = [&nsMsg, &records](const ns_rr &rr) -> void {
			int txt_len = *(unsigned char *) ns_rr_rdata(rr);
			char txt[256];
			memset(txt, 0, 256);
			if (txt_len <= 255){
				memcpy(txt, ns_rr_rdata(rr) + 1, txt_len);
				records.push_back(txt);
			}
		};

		for (int x = 0; x < ns_msg_count(nsMsg, ns_s_an); x++) {
			ns_rr rr;
			ns_parserr(&nsMsg, ns_s_an, x, &rr);
			ns_type type = ns_rr_type(rr);
			if (callbacks.count(type)) {
				callbacks[type](rr);
			}
		}

#endif
		if (records.empty())
			return false;

		return true;
	}

#endif

#if defined(HAVE_UNBOUND) && !defined(__ANDROID__)

namespace {

void appendTxtRdata(const char* data, int length, std::vector<std::string>& records)
{
	int offset = 0;
	while (offset < length) {
		const int txtLen = static_cast<unsigned char>(data[offset]);
		if (txtLen <= 0 || offset + 1 + txtLen > length) {
			break;
		}
		records.push_back(std::string(data + offset + 1, static_cast<std::size_t>(txtLen)));
		offset += 1 + txtLen;
	}
}

struct UbCtxDeleter {
	void operator()(ub_ctx* ctx) const
	{
		if (ctx != NULL) {
			ub_ctx_delete(ctx);
		}
	}
};

struct UbResultDeleter {
	void operator()(ub_result* result) const
	{
		if (result != NULL) {
			ub_resolve_free(result);
		}
	}
};

}

bool fetchDnsTxtSecure(const std::string& domain, const std::string& trustAnchor, std::vector<std::string>& records)
{
	records.clear();
	if (domain.empty() || trustAnchor.empty()) {
		return false;
	}

	std::unique_ptr<ub_ctx, UbCtxDeleter> ctx(ub_ctx_create());
	if (!ctx) {
		return false;
	}
	if (ub_ctx_add_ta(ctx.get(), trustAnchor.c_str()) != 0) {
		return false;
	}

	ub_result* raw = NULL;
	const int rv = ub_resolve(ctx.get(), domain.c_str(), 16 /* TXT */, 1 /* IN */, &raw);
	std::unique_ptr<ub_result, UbResultDeleter> result(raw);
	if (rv != 0 || !result || !result->secure || result->bogus || !result->havedata || result->data == NULL) {
		return false;
	}

	for (int i = 0; result->data[i] != NULL; ++i) {
		appendTxtRdata(result->data[i], result->len[i], records);
	}
	return !records.empty();
}

#else

bool fetchDnsTxtSecure(const std::string& domain, const std::string& trustAnchor, std::vector<std::string>& records)
{
	(void)domain;
	(void)trustAnchor;
	records.clear();
	return false;
}

#endif

}
