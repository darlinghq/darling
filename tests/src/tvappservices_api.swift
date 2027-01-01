// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Darling Developers

import Darwin
import Foundation
import TVAppServices

private struct CustomVideoItem: VideoItem {
	let id: String
}

@main
struct TVAppServicesAPITest {
	static var passed = 0
	static var failed = 0

	static func check(_ cond: Bool, _ msg: String) {
		if cond {
			passed += 1
		} else {
			failed += 1
			fputs("FAIL: \(msg)\n", stderr)
		}
	}

	static func expectInvalidIDError(_ body: () async throws -> Void, _ label: String) async {
		do {
			try await body()
			check(false, "\(label) should throw")
		} catch let err as NSError {
			check(err.domain == "TVAppServicesErrorDomain" && err.code == 1, "\(label) throws TVAppServicesErrorDomain code 1 (got \(err.domain):\(err.code))")
		}
	}

	static func main() async {
		// 0. dlopen/dlsym checks for all 19 target TVAppServices symbols
		if let handle = dlopen("/System/Library/PrivateFrameworks/TVAppServices.framework/TVAppServices", RTLD_NOW) {
			let syms = [
				"$s13TVAppServices10TVShowItemV6ratingAA6RatingVvg",
				"$s13TVAppServices10TVShowItemVMa",
				"$s13TVAppServices10TVShowItemVMn",
				"$s13TVAppServices10TVShowItemVSEAAMc",
				"$s13TVAppServices20VideoResourceRequestV4itemACyAA10TVShowItemVGAA0cH0_p_tcAFRszrlufC",
				"$s13TVAppServices20VideoResourceRequestV4itemACyAA9MovieItemVGAA0cH0_p_tcAFRszrlufC",
				"$s13TVAppServices20VideoResourceRequestV8responsexyYaKF",
				"$s13TVAppServices20VideoResourceRequestV8responsexyYaKFTu",
				"$s13TVAppServices20VideoResourceRequestVMn",
				"$s13TVAppServices6RatingV5valueSivg",
				"$s13TVAppServices6RatingVMa",
				"$s13TVAppServices9MovieItemV6ratingAA6RatingVvg",
				"$s13TVAppServices9MovieItemVMa",
				"$s13TVAppServices9MovieItemVMn",
				"$s13TVAppServices9MovieItemVSEAAMc",
				"$s13TVAppServices9VideoItemMp",
				"$s13TVAppServices9VideoItemP2idSSvgTq",
				"$s13TVAppServices9VideoItemPSETb",
				"$s13TVAppServices9VideoItemPSeTb",
			]
			for s in syms {
				check(dlsym(handle, s) != nil, "dlsym TVAppServices \(s)")
			}
			dlclose(handle)
		} else {
			check(false, "dlopen TVAppServices.framework failed")
		}

		// 1. Rating, MovieItem, TVShowItem defaults, Hashable, Codable
		let rating = Rating(value: 85)
		check(rating.value == 85 && Set([rating, Rating(value: 85)]).count == 1, "Rating value & Hashable")

		let defaultMovie = MovieItem(id: "m-def")
		let defaultShow = TVShowItem(id: "s-def")
		check(defaultMovie.rating.value == 0 && defaultShow.rating.value == 0, "Default rating == 0")

		let movie = MovieItem(id: "movie-1", rating: rating)
		let show = TVShowItem(id: "show-1", rating: Rating(value: 92))
		check(movie.id == "movie-1" && movie.rating.value == 85, "MovieItem properties")
		check(show.id == "show-1" && show.rating.value == 92, "TVShowItem properties")
		check(Set([movie, MovieItem(id: "movie-1", rating: Rating(value: 85))]).count == 1, "MovieItem Hashable")
		check(Set([show, TVShowItem(id: "show-1", rating: Rating(value: 92))]).count == 1, "TVShowItem Hashable")

		do {
			let mData = try JSONEncoder().encode(movie)
			let mDec = try JSONDecoder().decode(MovieItem.self, from: mData)
			check(mDec == movie, "MovieItem Codable round-trip")

			let sData = try JSONEncoder().encode(show)
			let sDec = try JSONDecoder().decode(TVShowItem.self, from: sData)
			check(sDec == show, "TVShowItem Codable round-trip")
		} catch {
			check(false, "Codable round-trip failed: \(error)")
		}

		// 2. VideoResourceRequest<MovieItem> & VideoResourceRequest<TVShowItem> (incl. Sendable & cross-type)
		let sendableMovieReq: Sendable = VideoResourceRequest<MovieItem>(item: movie)
		_ = sendableMovieReq
		do {
			let sameMovie = try await VideoResourceRequest<MovieItem>(item: movie).response()
			check(sameMovie == movie, "VideoResourceRequest<MovieItem> preserves MovieItem")

			let customMovie = try await VideoResourceRequest<MovieItem>(item: CustomVideoItem(id: "c-1")).response()
			check(customMovie.id == "c-1" && customMovie.rating.value == 0, "VideoResourceRequest<MovieItem> converts custom VideoItem")

			let crossMovie = try await VideoResourceRequest<MovieItem>(item: show).response()
			check(crossMovie.id == "show-1" && crossMovie.rating.value == 0, "VideoResourceRequest<MovieItem> cross-converts TVShowItem")

			let sameShow = try await VideoResourceRequest<TVShowItem>(item: show).response()
			check(sameShow == show, "VideoResourceRequest<TVShowItem> preserves TVShowItem")

			let customShow = try await VideoResourceRequest<TVShowItem>(item: CustomVideoItem(id: "c-2")).response()
			check(customShow.id == "c-2" && customShow.rating.value == 0, "VideoResourceRequest<TVShowItem> converts custom VideoItem")
		} catch {
			check(false, "VideoResourceRequest unexpected throw: \(error)")
		}

		// 3. Negative paths: empty & whitespace IDs on MovieItem/TVShowItem/CustomVideoItem
		await expectInvalidIDError({ _ = try await VideoResourceRequest<MovieItem>(item: MovieItem(id: "")).response() }, "Empty MovieItem id")
		await expectInvalidIDError({ _ = try await VideoResourceRequest<MovieItem>(item: MovieItem(id: "  \t\n")).response() }, "Whitespace MovieItem id")
		await expectInvalidIDError({ _ = try await VideoResourceRequest<TVShowItem>(item: TVShowItem(id: "")).response() }, "Empty TVShowItem id")
		await expectInvalidIDError({ _ = try await VideoResourceRequest<TVShowItem>(item: TVShowItem(id: "   ")).response() }, "Whitespace TVShowItem id")
		await expectInvalidIDError({ _ = try await VideoResourceRequest<MovieItem>(item: CustomVideoItem(id: "")).response() }, "Empty CustomVideoItem id")

		// 4. Deterministic cancellation directly inside response()
		let cancelled = Task { () throws -> MovieItem in
			withUnsafeCurrentTask { $0?.cancel() }
			return try await VideoResourceRequest<MovieItem>(item: movie).response()
		}
		do {
			_ = try await cancelled.value
			check(false, "Cancelled task should throw CancellationError inside response()")
		} catch is CancellationError {
			check(true, "Cancelled task throws CancellationError inside response()")
		} catch {
			check(false, "Unexpected cancellation error: \(error)")
		}

		if failed == 0 {
			print("PASS \(passed) checks")
		} else {
			print("FAIL \(failed) of \(passed + failed) checks")
		}
		exit(failed == 0 ? 0 : 1)
	}
}
