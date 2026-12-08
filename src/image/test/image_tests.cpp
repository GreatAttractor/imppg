#include "image/image.h"

#include <boost/test/unit_test.hpp>
#include <filesystem>
#include <fstream>
#include <string>

namespace
{

constexpr unsigned SIZE = 16;

/// Left half: `low`, right half: `high`.
c_Image CreateStepImage(float low, float high)
{
    c_Image img{SIZE, SIZE, PixelFormat::PIX_MONO32F};
    for (unsigned y = 0; y < SIZE; y++)
        for (unsigned x = 0; x < SIZE; x++)
            img.GetRowAs<float>(y)[x] = x < SIZE/2 ? low : high;
    return img;
}

c_Image TranslateBySubpixelOffset(const c_Image& src)
{
    c_Image dest{SIZE, SIZE, PixelFormat::PIX_MONO32F};
    c_Image::ResizeAndTranslate(src.GetBuffer(), dest.GetBuffer(), 0, 0, SIZE - 1, SIZE - 1, 0.5f, 0.5f, true);
    return dest;
}

void CheckInteriorRange(const c_Image& img, float low, float high)
{
    // the 2-pixel border is copied without interpolation
    for (unsigned y = 2; y < SIZE - 2; y++)
        for (unsigned x = 2; x < SIZE - 2; x++)
        {
            const float value = img.GetRowAs<float>(y)[x];
            BOOST_CHECK_GE(value, low);
            BOOST_CHECK_LE(value, high);
        }
}

}

BOOST_AUTO_TEST_CASE(SubpixelTranslationKeepsValuesAboveOne)
{
    const auto result = TranslateBySubpixelOffset(CreateStepImage(1000.0f, 50000.0f));

    CheckInteriorRange(result, 0.0f, 50000.0f);
    BOOST_CHECK_CLOSE(result.GetRowAs<float>(8)[4], 1000.0f, 0.001f);
    BOOST_CHECK_CLOSE(result.GetRowAs<float>(8)[12], 50000.0f, 0.001f);
}

BOOST_AUTO_TEST_CASE(SubpixelTranslationClampsOvershootOfNormalizedImage)
{
    CheckInteriorRange(TranslateBySubpixelOffset(CreateStepImage(0.0f, 1.0f)), 0.0f, 1.0f);
}

#if USE_CFITSIO
BOOST_AUTO_TEST_CASE(LoadingPreservingValuesDoesNotClipFloatFits)
{
    const auto path = std::filesystem::temp_directory_path() / "imppg_image_test.fit";
    BOOST_REQUIRE(CreateStepImage(-5.0f, 50000.0f).SaveToFile(path, OutputBitDepth::Unchanged, OutputFileType::FITS));

    const auto preserved = LoadImagePreservingValues(path);
    const auto clipped = LoadImage(path, std::nullopt, nullptr, false);
    const auto asMono32f = LoadImagePreservingValues(path, nullptr, PixelFormat::PIX_MONO32F);
    std::filesystem::remove(path);

    BOOST_REQUIRE(preserved.has_value());
    BOOST_CHECK_EQUAL(preserved->GetRowAs<float>(0)[0], -5.0f);
    BOOST_CHECK_EQUAL(preserved->GetRowAs<float>(0)[SIZE - 1], 50000.0f);

    // conversion to 32-bit floating-point keeps the values as well
    BOOST_REQUIRE(asMono32f.has_value());
    BOOST_CHECK_EQUAL(asMono32f->GetRowAs<float>(0)[SIZE - 1], 50000.0f);

    // regular loading still limits values to [0; 1]
    BOOST_REQUIRE(clipped.has_value());
    BOOST_CHECK_EQUAL(clipped->GetRowAs<float>(0)[0], 0.0f);
    BOOST_CHECK_EQUAL(clipped->GetRowAs<float>(0)[SIZE - 1], 1.0f);
}

BOOST_AUTO_TEST_CASE(SavingKeepsMetadataAndRowOrder)
{
    const auto dir = std::filesystem::temp_directory_path();
    const auto source = dir / "imppg_metadata_source.fits";
    const auto output = dir / "imppg_metadata_output.fit";

    // 2x2 8-bit image with a hand-written header
    std::string header;
    for (std::string card: {
        "SIMPLE  =                    T",
        "BITPIX  =                    8",
        "NAXIS   =                    2",
        "NAXIS1  =                    2",
        "NAXIS2  =                    2",
        "BZERO   =                  100",
        "CRPIX1  =                  1.0",
        "ROWORDER= 'TOP-DOWN'",
        "DATE-OBS= '2000-01-02T03:04:05'",
        "EXPTIME =                  0.5",
        "GAIN    =                   71",
        "HISTORY Stacked.",
        "END"})
    {
        card.resize(80, ' ');
        header += card;
    }
    header.resize(2880, ' ');
    std::string data{"\x01\x02\x03\x04", 4};
    data.resize(2880, '\0');
    std::ofstream{source, std::ios::binary} << header << data;

    c_Image image{2, 2, PixelFormat::PIX_MONO32F};
    for (unsigned i = 0; i < 4; i++) { image.GetRowAs<float>(i / 2)[i % 2] = static_cast<float>(i); }

    BOOST_REQUIRE(SaveFitsKeepingMetadata(image, output, source));

    std::string saved(2880, '\0');
    std::ifstream{output, std::ios::binary}.read(saved.data(), saved.size());
    const auto reloaded = LoadImagePreservingValues(output);
    std::filesystem::remove(source);
    std::filesystem::remove(output);

    for (const char* expected: {"ROWORDER= 'TOP-DOWN'", "DATE-OBS= '2000-01-02T03:04:05'", "EXPTIME ", "GAIN ",
        "HISTORY Stacked.", "HISTORY Processed in ImPPG."})
    {
        BOOST_CHECK_MESSAGE(saved.find(expected) != std::string::npos, expected);
    }
    BOOST_CHECK(saved.find("BZERO") == std::string::npos);
    BOOST_CHECK(saved.find("CRPIX1") == std::string::npos);

    BOOST_REQUIRE(reloaded.has_value());
    for (unsigned i = 0; i < 4; i++) { BOOST_CHECK_EQUAL(reloaded->GetRowAs<float>(i / 2)[i % 2], static_cast<float>(i)); }
}
#endif
