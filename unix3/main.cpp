// Сборка:
//	sudo apt install libssl-dev
//	g++ -std=c++17 -O2 -Wall -Wextra main.cpp -o lab3 -lssl -lcrypto
#include <iostream>
#include <filesystem>
#include <fstream>
#include <vector> 
#include <map>
#include <string>
#include <sstream>
#include <iomanip>
#include <system_error>
#include <sys/stat.h>
#include <openssl/evp.h>

namespace filesystem = std::filesystem;
bool get_sha1(const filesystem::path& path, std::string& result) {
	std::ifstream file(path, std::ios::binary);
	if (!file)
		return false;
	EVP_MD_CTX* context = EVP_MD_CTX_new();
	if (context == nullptr)
		return false;
	bool success = EVP_DigestInit_ex(context,EVP_sha1(), nullptr) == 1;
	char buffer[4096];
	while (success && file) {
		file.read(buffer, sizeof(buffer));
		std::streamsize count = file.gcount();
		if (count > 0 && EVP_DigestUpdate(context, buffer, static_cast<size_t>(count)) != 1) {
			success = false;
		}
	}
	if (file.bad()) 
		success = false;
	unsigned char hash[EVP_MAX_MD_SIZE];
	unsigned int length = 0;
	if (success && EVP_DigestFinal_ex(context, hash, &length) != 1) {
		success = false;
	}
	EVP_MD_CTX_free(context);
	if (!success)
		return false;
	std::ostringstream output;
	for (unsigned int i = 0; i < length; i++) {
		output << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
	}
	result = output.str();
	return true;
}

bool same_filesystem(const filesystem::path& a, const filesystem::path& b) {
	struct stat sa{}, sb{};
	if (::stat(a.c_str(), &sa) != 0)
		return false;
	if (::stat(b.c_str(), &sb) != 0)
		return false;
	return sa.st_dev == sb.st_dev;
}
bool replace_with_link(const filesystem::path& original, const filesystem::path& duplicate) {
	std::error_code error;
	if (filesystem::equivalent(original, duplicate, error) && !error)
		return false;
	if (!same_filesystem(original, duplicate)) {
		std::cerr << "Разные фс: " << original  << " и " <<duplicate << " - ссылка невозможна\n";
		return false;
	}
	filesystem::path temporary;
	bool created = false;
	for (int i  = 0; i < 1000; i++) {
		temporary = duplicate.parent_path() / (duplicate.filename().string() + ".link_tmp_" + std::to_string(i));
		if (filesystem::exists(temporary, error)) {
			error.clear();
			continue;
		}
		if (error) { 
			std::cerr << "Ошибка при проверке временного файла: " << error.message() << '\n';
			return false;
		}
		filesystem::create_hard_link(original, temporary, error);
		if (!error) { 
			created = true;
			break;
		}
		if  (error != std::errc::file_exists) {
			std::cerr << "Ошибка создания ссылки: "  <<error.message() << '\n';
			return false;
		}
	}
	if (!created) {
		std::cerr<< "Не удалось создать временную ссылку\n";
		return false;
	}
	filesystem::rename(temporary, duplicate, error);
	if (error) {
		std::cerr << "Ошибка замены файла:" << error.message() << '\n';
		std::error_code remove_error;
		filesystem::remove(temporary,remove_error);
		return false;
	}
	return true;
}

int main(int argc, char* argv[]) {
	if(argc != 2) {
		std::cout << "Использование: " << argv[0]  <<  " <каталог>\n";
		return 1;
	}
	filesystem::path directory = argv[1];
	std::error_code error;
	if(!filesystem::exists(directory, error) || error || !filesystem::is_directory(directory, error) || error) {
		std::cerr << "Указанный путь не является каталогом\n";
		return 1;
	}
	std::vector<filesystem::path> files;
	filesystem::recursive_directory_iterator iterator(directory, filesystem::directory_options::skip_permission_denied, error); 

	filesystem::recursive_directory_iterator end;
	while(iterator != end) {
		std::error_code type_error;
		filesystem::file_status status = iterator->symlink_status(type_error);
		if (!type_error	&& filesystem::is_regular_file(status)) 
			files.push_back(iterator->path());
		iterator.increment(error);
		if (error) {
			std::cerr << "Ошибка обхода: " <<error.message() << '\n';
			error.clear();
		}
	} 
	std::map<std::string, filesystem::path> hashes;
	for (const filesystem::path& path:files){
		std::string hash;
		if (!get_sha1(path, hash)) {
			std::cerr << "Не удалось вычислить хэш:  " << path  << '\n';
			continue;
		}
		auto  found = hashes.find(hash);
		if (found == hashes.end()) {
			hashes[hash] = path;
		} else {
			if (replace_with_link(found->second, path)) {
				std::cout << "Жесткая ссылка: " << path << " -> "  << found->second << '\n';
			}
		}
	}
	std::cout << "Обработка завершена. Файлов было проверено:  " << files.size() << '\n';
	return 0;
}
