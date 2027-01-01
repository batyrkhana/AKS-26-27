// Bat 01/01/2027 - All of these are laptop side tests
#ifndef ARDUINO
#include <unity.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <string.h>
#include "sd_writer.h"
#include "sd_writer_fake.h"

namespace fs = std::filesystem;
static FileHeader header;
static uint8_t block[logSettings::blockBytes];
static fs::path testFolder;
static fs::path startFolder;

// Bat 01/01/2027 - helper functions
static std::string readFile(const char* name) {
    std::ifstream file(name, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(file), {});
}

static bool writeFilled(uint8_t value) {
    memset(block, value, sizeof(block));
    return writeBlock(block);
}

static void expectState(CardState expected) {
    TEST_ASSERT_EQUAL_UINT8((uint8_t)expected, (uint8_t)cardState());
}

// Bat 01/01/2027 - unity tests
void setUp() {
    fs::create_directory(testFolder);
    fs::current_path(testFolder);
    setFakeCardMissing(false);
    setFakeCardBusy(false);
    setFakeCardBroken(false);
    setFakeCardSpace(logSettings::fileBytes);
    memset(&header, 0x5A, sizeof(header));
}

void tearDown() {
    closeCard();
    fs::current_path(startFolder);
    fs::remove_all(testFolder);
}

// Bat 01/01/2027 - Tests for normal sd card operations
static void savesHeaderAndBlocks() {
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_EQUAL_STRING("LOG0001.BIN", cardFileName());
    TEST_ASSERT_TRUE(cardIsFree());
    TEST_ASSERT_TRUE(writeFilled(1));
    TEST_ASSERT_TRUE(writeFilled(2));
    TEST_ASSERT_TRUE(saveProgress());
    closeCard();

    const std::string expected = std::string(4096, '\x5A') + std::string(512, '\1') + std::string(512, '\2');
    TEST_ASSERT_TRUE(readFile("LOG0001.BIN") == expected);
    TEST_ASSERT_EQUAL_STRING("", cardFileName());
    expectState(CardState::notStarted);
}

static void neverOverwritesAnOldLog() {
    { std::ofstream old("LOG0001.BIN"); old << "old flight"; }
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_EQUAL_STRING("LOG0002.BIN", cardFileName());
    TEST_ASSERT_TRUE(writeFilled(1));
    closeCard();
    TEST_ASSERT_TRUE(readFile("LOG0001.BIN") == "old flight");
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_EQUAL_STRING("LOG0003.BIN", cardFileName());
}

static void nothingWorksBeforeStartOrAfterClose() {
    TEST_ASSERT_FALSE(cardIsFree());
    TEST_ASSERT_FALSE(writeFilled(1));
    TEST_ASSERT_FALSE(saveProgress());
    closeCard();                        
    TEST_ASSERT_TRUE(startCard(header));
    closeCard();
    closeCard();
    TEST_ASSERT_FALSE(cardIsFree());
    TEST_ASSERT_FALSE(writeFilled(1));
    TEST_ASSERT_EQUAL_UINT32(4096, fs::file_size("LOG0001.BIN"));
}

// Bat 01/01/2027 - tests for when shit hits the fan
static void missingCard() {
    setFakeCardMissing(true);
    TEST_ASSERT_FALSE(startCard(header));
    expectState(CardState::noCard);
    TEST_ASSERT_EQUAL_STRING("", cardFileName());
    TEST_ASSERT_FALSE(cardIsFree());
    TEST_ASSERT_FALSE(writeFilled(1));
    TEST_ASSERT_FALSE(saveProgress());
    TEST_ASSERT_TRUE(fs::is_empty(testFolder));
}

static void busyCardRecovers() {
    TEST_ASSERT_TRUE(startCard(header));
    setFakeCardBusy(true);
    TEST_ASSERT_FALSE(cardIsFree());
    expectState(CardState::ready);
    setFakeCardBusy(false);
    TEST_ASSERT_TRUE(cardIsFree());
}

static void oneBadWriteDoesNotEndTheLog() {
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_TRUE(writeFilled(1));
    setFakeCardBroken(true);
    TEST_ASSERT_FALSE(writeFilled(2));
    expectState(CardState::ready);      
    setFakeCardBroken(false);
    TEST_ASSERT_FALSE(writeFilled(2)); 
    TEST_ASSERT_FALSE(cardIsFree());    
    TEST_ASSERT_TRUE(cardIsFree());
    TEST_ASSERT_TRUE(writeFilled(2));
    TEST_ASSERT_EQUAL_UINT32(1, cardProblems());
    closeCard();
    TEST_ASSERT_TRUE(readFile("LOG0001.BIN").substr(4096) == std::string(512, '\1') + std::string(512, '\2'));
}

static void brokenCardGivesUpAfterManyTries() {
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_TRUE(writeFilled(1));
    setFakeCardBroken(true);
    TEST_ASSERT_FALSE(writeFilled(2));
    for (uint32_t i = 1; i < logSettings::mostCardTries; i++) cardIsFree();
    expectState(CardState::ready);
    cardIsFree();                       
    expectState(CardState::failed);
    setFakeCardBroken(false);           
    TEST_ASSERT_FALSE(cardIsFree());
    TEST_ASSERT_FALSE(writeFilled(3));
    closeCard();
    expectState(CardState::failed);
    TEST_ASSERT_EQUAL_UINT32(4096 + 512, fs::file_size("LOG0001.BIN"));
}

static void brokenSaveIsTriedAgain() {
    TEST_ASSERT_TRUE(startCard(header));
    setFakeCardBroken(true);
    TEST_ASSERT_FALSE(saveProgress());
    expectState(CardState::ready);
    setFakeCardBroken(false);
    TEST_ASSERT_FALSE(cardIsFree());
    TEST_ASSERT_TRUE(saveProgress());
}

static void stopsWhenFull() {
    setFakeCardSpace(4096 + 2 * 512 + 511);     
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_TRUE(writeFilled(1));
    TEST_ASSERT_TRUE(writeFilled(2));
    TEST_ASSERT_FALSE(writeFilled(3));
    expectState(CardState::full);
    TEST_ASSERT_FALSE(cardIsFree());
    closeCard();
    expectState(CardState::full);               
    TEST_ASSERT_EQUAL_UINT32(4096 + 2 * 512, fs::file_size("LOG0001.BIN"));
}

static void lastBlockFitsExactly() {
    setFakeCardSpace(4096 + 512);
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_TRUE(writeFilled(1));
    expectState(CardState::ready);
    TEST_ASSERT_FALSE(writeFilled(2));
}

static void noSpaceForTheHeader() {
    setFakeCardSpace(4095);
    TEST_ASSERT_FALSE(startCard(header));
    expectState(CardState::full);
    TEST_ASSERT_TRUE(fs::is_empty(testFolder));
}

static void startsAgainAfterAProblem() {
    setFakeCardBroken(true);
    TEST_ASSERT_FALSE(startCard(header));
    expectState(CardState::failed);
    setFakeCardBroken(false);
    TEST_ASSERT_TRUE(startCard(header));
    TEST_ASSERT_TRUE(writeFilled(1));
}

int main() {
    startFolder = fs::current_path();
    testFolder = fs::temp_directory_path() / "acs_card_writer_test";
    fs::remove_all(testFolder);        
    UNITY_BEGIN();
    RUN_TEST(nothingWorksBeforeStartOrAfterClose);  
    RUN_TEST(savesHeaderAndBlocks);
    RUN_TEST(neverOverwritesAnOldLog);
    RUN_TEST(missingCard);
    RUN_TEST(busyCardRecovers);
    RUN_TEST(oneBadWriteDoesNotEndTheLog);
    RUN_TEST(brokenCardGivesUpAfterManyTries);
    RUN_TEST(brokenSaveIsTriedAgain);
    RUN_TEST(stopsWhenFull);
    RUN_TEST(lastBlockFitsExactly);
    RUN_TEST(noSpaceForTheHeader);
    RUN_TEST(startsAgainAfterAProblem);
    return UNITY_END();
}
#endif
